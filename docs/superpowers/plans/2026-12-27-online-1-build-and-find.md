# Online Part 1: Build, Listen, Find the Switches - Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Get the unchanged game running on both PCs, record every Xbox Live call it makes, and change one dip switch in a real match.

**Architecture:** Two tracks that share no files. Track A (online) adds a call log to the game, made by replacing the toolkit's Xbox Live functions from the game's own code. Track B (dip switches) adds the list of rules and puts chosen rules into a match. Sessions, joining and rule syncing get their own plans, written from what these two tracks find.

**Tech Stack:** C++23, CMake 3.25+, Ninja, Clang 18+, ReXGlue SDK `sf3-latest-nightly-20261031-c1cf3fa5`, Python 3.10+ (standard library only).

**Spec:** `docs/superpowers/specs/2026-12-27-online-match-rules-design.md`

## Global Constraints

- Base branch is `online`, started from upstream `dev` (v0.2.0-beta). Build with the title update (`--tu`).
- Title ID `58410B16`; title update `tu00000003_00000000`, media ID `6981678F`.
- Never commit game files, `assets/`, `generated/` or a built game. This repository is public.
- No code from 3SX (AGPL). Code taken from Dwreckgg/doa4-online (MIT) keeps its notice in `THIRD_PARTY_NOTICES.md`.
- Never connect to Dwreckgg's live server.
- With the new settings off, the game behaves exactly as it does upstream.

## Review Focus

- The same call every frame: the log must not grow without limit (Task 2).
- A log folder that can't be written: the game still starts, with one warning (Task 3).
- An unknown Xbox Live message: logged by number, never dropped (Task 2).
- Rules with a value out of range, or an unused byte changed: refused (Task 5).
- Rules left on after leaving online: offline matches must not change (Task 7).

## Files

| File | Job | Track |
|------|-----|-------|
| `src/online/live_log.h`, `.cpp` | Turn a call into a log line and fold repeats. No toolkit or Windows code | A |
| `src/online/live_intercept.cpp` | Replace the Live functions, call the originals, write the log | A |
| `src/rules/match_rules.h`, `.cpp` | The 48 switches, defaults, checks and checksum. No toolkit code | B |
| `src/rules/rules_hook.cpp` | Put chosen rules into a match | B |
| `tests/host/CMakeLists.txt`, `tests/host/live_log_test.cpp` | Tests that need no game files | A |
| `tests/host/match_rules_test.cpp` | Tests that need no game files | B |

---

### Task 1: Baseline build (both PCs)

**Files:** none changed.

- [ ] **Step 1:** Put the XBLA package and the title update in the repository folder.
- [ ] **Step 2:** Run `python scripts/download-sdk.py --pinned`. Expected: `SDK installed to`.
- [ ] **Step 3:** Run `python scripts/extract_game_xbla.py`, then `python scripts/extract_tu.py`. Expected: `assets/default.xex` and `assets/default.xexp` exist.
- [ ] **Step 4:** Run `python scripts/build.py --release --tu <path to the title update>`. Expected: exit code 0.
- [ ] **Step 5:** Run `python scripts/run.py` and finish one offline Versus match. Expected: no crash.
- [ ] **Step 6:** Write the PC, Windows version, GPU and result in `docs/online/STATUS.md` and commit it.

### Task 2: Log lines (Track A, needs no game files)

**Files:** Create `src/online/live_log.h`, `src/online/live_log.cpp`, `tests/host/CMakeLists.txt`, `tests/host/live_log_test.cpp`

**Interfaces:**
- Produces, in namespace `sf3tsoereborn::online`:
  - `std::string FormatCall(std::string_view name, std::span<const uint32_t> args, uint32_t result);`
  - `std::string_view XgiMessageName(uint32_t message);` returns `""` when unknown
  - `class CallFolder { public: explicit CallFolder(size_t max_lines); std::vector<std::string> Add(std::string line); std::vector<std::string> Flush(); };`

- [ ] **Step 1: Write the failing tests**

```cpp
const uint32_t a[] = {0xFB, 0x000B0010, 0x1C};
CHECK(FormatCall("XMsgInProcessCall", a, 0) == "XMsgInProcessCall 0xfb 0xb0010 0x1c -> 0x0");
CHECK(XgiMessageName(0x000B0010) == "XSessionCreate");
CHECK(XgiMessageName(0x000B0016) == "XSessionSearch");
CHECK(XgiMessageName(0x000BFFFF) == "");

CallFolder f(3);
CHECK(f.Add("a") == std::vector<std::string>{"a"});
CHECK(f.Add("a").empty());
CHECK(f.Add("b") == (std::vector<std::string>{"  (x2)", "b"}));  // "a" came twice in all
CHECK(f.Add("c") == std::vector<std::string>{"log limit reached"});  // three lines are already out
CHECK(f.Add("d").empty());
```

- [ ] **Step 2:** Run `cmake -S tests/host -B out/host -G Ninja && cmake --build out/host && ctest --test-dir out/host --output-on-failure`. Expected: build fails, `live_log.h` not found.
- [ ] **Step 3:** Implement both files. `CallFolder` folds only immediate repeats. A repeat count is written when a different line arrives or on `Flush()`. Every returned line counts toward `max_lines`; the limit notice is returned once. Take the names for messages `0x000B0006` to `0x000B0071` from the log strings in the toolkit's `src/kernel/xam/apps/xgi_app.cpp`.
- [ ] **Step 4:** Run the command from Step 2. Expected: `100% tests passed`.
- [ ] **Step 5:** Commit: `feat(online): format and fold Live call log lines`.

### Task 3: Intercept the Live calls (Track A, needs Task 1)

**Files:** Create `src/online/live_intercept.cpp`. Modify `CMakeLists.txt` (add both `src/online` files to `SF3TSOEREBORN_SOURCES`).

**Interfaces:**
- Consumes: `FormatCall`, `XgiMessageName`, `CallFolder` from Task 2.
- Produces: `PPCFunc* OriginalImport(const char* name);` and the setting `online_log_calls` (bool, default `false`).

- [ ] **Step 1: Prove the idea with one function.** Replace `__imp__XMsgStartIORequest` with `REX_HOOK_RAW`, as `src/xbox_live.cpp` replaces `XamUserGetSigninState`. `OriginalImport` finds the toolkit's own copy with `GetProcAddress` on the loaded `rexruntime` library (Windows) or `dlsym(RTLD_NEXT, name)` (Linux).
- [ ] **Step 2:** Build, run, and open the online menu. Expected: the original is found and its call count goes up.
- [ ] **Decision:** if the original can't be found, stop. Port the `live_hooks` table from Dwreckgg's toolkit fork into our own fork of the toolkit instead, and update this plan.
- [ ] **Step 3:** Cover the rest the same way: `XMsgInProcessCall`, `XMsgCancelIORequest`, `XamUserGetXUID`, `XamUserGetName`, `XamSessionCreateHandle`, `XamSessionRefObjByHandle`, `XNotifyGetNext`, and `NetDll_` + `XNetStartup`, `XNetGetTitleXnAddr`, `XNetXnAddrToInAddr`, `XNetInAddrToXnAddr`, `XNetRegisterKey`, `XNetUnregisterKey`, `XNetCreateKey`, `XNetConnect`, `XNetGetConnectStatus`, `XNetQosListen`, `XNetQosLookup`, `XNetQosRelease`, `XNetGetEthernetLinkStatus`, `socket`, `bind`, `sendto`, `recvfrom`, `WSASendTo`, `WSARecvFrom`, `closesocket`. Also log calls to the three functions already replaced in `src/xbox_live.cpp`.
- [ ] **Step 4:** Write the log to `logs/live_calls.log`, 20,000 lines at most. If it can't be opened, write one warning to the normal log and carry on.
- [ ] **Step 5:** Run with `online_log_calls = false`. Expected: no log file, and an offline match plays as in Task 1.
- [ ] **Step 6:** Commit: `feat(online): log the game's Xbox Live calls`.

### Task 4: Record what the game asks for (Track A, needs Task 3)

**Files:** Create `docs/online/live-calls.md`

- [ ] **Step 1:** With the log on, do each of these in a fresh run: open the online menu; create a player match; search for a player match; start a ranked search; leave a lobby.
- [ ] **Step 2:** For each action, list the calls in order, what the toolkit answered, and the point where the game gave up.
- [ ] **Step 3:** Mark each call: works, must be answered, or not needed for a two-player match.
- [ ] **Step 4:** Commit. This file is the input for Part 2, "two copies on one PC".

> Tasks 5 to 7 replace the memory search first planned here. The switches were found by reading the game file; see
> `docs/online/dip-switches.md`.

### Task 5: Rules data (Track B, needs no game files)

**Files:** Create `src/rules/match_rules.h`, `src/rules/match_rules.cpp`, `tests/host/match_rules_test.cpp`. Add the test to `tests/host/CMakeLists.txt` (create that file if Track A hasn't yet).

**Interfaces:** in namespace `sf3tsoereborn::rules`:
- `using RuleBytes = std::array<uint8_t, 72>;`
- `struct Switch { uint8_t byte; const char* name; uint8_t def; uint8_t max; };` and `std::span<const Switch> Switches();` (48 entries)
- `const RuleBytes& DefaultRules();`
- `bool IsValid(const RuleBytes& r);` every listed switch is within 0 to `max`, every other byte is the default
- `uint32_t Checksum(const RuleBytes& r);` CRC-32
- `std::vector<const Switch*> Changed(const RuleBytes& r);`

- [x] **Step 1: Write the failing tests**

```cpp
CHECK(Switches().size() == 48);
CHECK(DefaultRules()[0] == 1);                 // ground parry on
CHECK(IsValid(DefaultRules()));
CHECK(Changed(DefaultRules()).empty());
RuleBytes r = DefaultRules(); r[0] = 0;
CHECK(IsValid(r));
CHECK(Changed(r).size() == 1 && std::string_view(Changed(r)[0]->name) == "Ground parry");
CHECK(Checksum(r) != Checksum(DefaultRules()));
r[0] = 9;  CHECK(!IsValid(r));                 // out of range
r = DefaultRules(); r[70] ^= 1; CHECK(!IsValid(r));  // unused byte changed
```

- [x] **Step 2:** Run `cmake -S tests/host -B out/host -G Ninja && cmake --build out/host && ctest --test-dir out/host --output-on-failure`. Expected: build fails, header not found.
- [x] **Step 3:** Implement, using the byte, name and default columns in `docs/online/dip-switches.md`. `max` is 1, or 3 for parry input time, red parry input time, guard distance and EX move energy.
- [x] **Step 4:** Run Step 2 again. Expected: `100% tests passed`. Commit: `feat(rules): dip switch data`.

### Task 6: Find the addresses in the title update version (Track B, needs `default.xexp`)

- [ ] **Step 1:** Apply `default.xexp` to `default.xex` and find each function in the address table again, by matching its instructions and the default rules bytes.
- [ ] **Step 2:** Add a title update column to the address table in `docs/online/dip-switches.md`. Commit.

### Task 7: Change a rule in a real match (Track B, needs Tasks 1, 5 and 6)

**Files:** Create `src/rules/rules_hook.cpp`. Modify `CMakeLists.txt`.

**Interfaces:** `void SetRulesOverride(std::optional<RuleBytes> r);` and a test setting `rules_test_ground_parry_off` (bool, default `false`).

- [ ] **Before Step 1:** Settle the 24 unlisted bytes and the sum ("Still to do" in `docs/online/dip-switches.md`). Until then `DefaultRules()` holds placeholders and must not be copied over the whole block.
- [ ] **Step 1:** Hook the "applies a rule set" function. With an override set and valid, copy it over the guest's 72 bytes, then call the original. With none set, only call the original.
- [ ] **Step 2:** Turn the test setting on and play offline Versus. Expected: ground parry doesn't work, and air parry still does.
- [ ] **Step 3:** Turn it off. Expected: the game is unchanged.
- [ ] **Step 4:** Check the remaining switches one at a time and record each result in `docs/online/dip-switches.md`. Commit.

---

## What comes next, and why it isn't here

| Part | Needs |
|------|-------|
| 2. Two copies on one PC finish a match | Task 4's list of calls |
| 3. Join codes and playing over the internet | Part 2 |
| 4. Match rules: screen, Accept, sync, checksum | Task 7, and Part 2 |
