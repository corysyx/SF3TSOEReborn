# Online Part 1: Build, Listen, Find the Switches - Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Get the unchanged game running on both PCs, record every Xbox Live call it makes, and find where one dip switch lives in memory.

**Architecture:** Two tracks that share no files. Track A (online) adds a call log to the game, made by replacing the toolkit's Xbox Live functions from the game's own code. Track B (dip switches) adds a memory snapshot button and a script that compares snapshots. Sessions, joining and rule syncing get their own plans, written from what these two tracks find.

**Tech Stack:** C++23, CMake 3.25+, Ninja, Clang 18+, ReXGlue SDK `sf3-latest-nightly-20261031-c1cf3fa5`, Python 3.10+ (standard library only).

**Spec:** `docs/superpowers/specs/2026-12-27-online-match-rules-design.md`

## Global Constraints

- Base branch is `online`, started from upstream `dev` (v0.2.0-beta). Build with the title update (`--tu`).
- Title ID `58410B16`; title update `tu00000003_00000000`, media ID `6981678F`.
- Never commit game files, `assets/`, `generated/`, memory snapshots or a built game. This repository is public.
- No code from 3SX (AGPL). Code taken from Dwreckgg/doa4-online (MIT) keeps its notice in `THIRD_PARTY_NOTICES.md`.
- Never connect to Dwreckgg's live server.
- With the new settings off, the game behaves exactly as it does upstream.

## Review Focus

- The same call every frame: the log must not grow without limit (Task 2).
- A log folder that can't be written: the game still starts, with one warning (Task 3).
- An unknown Xbox Live message: logged by number, never dropped (Task 2).
- Snapshots of different sizes: a clear error, not a wrong answer (Task 5).
- A switch changed back to its first value: only addresses that also changed back are kept (Task 5).

## Files

| File | Job | Track |
|------|-----|-------|
| `src/online/live_log.h`, `.cpp` | Turn a call into a log line and fold repeats. No toolkit or Windows code | A |
| `src/online/live_intercept.cpp` | Replace the Live functions, call the originals, write the log | A |
| `src/rules/mem_snapshot.h`, `.cpp` | Save the game's writable memory to a file | B |
| `scripts/mem_diff.py` | Compare snapshots | B |
| `tests/host/CMakeLists.txt`, `tests/host/live_log_test.cpp` | Tests that need no game files | A |
| `tests/test_mem_diff.py` | Tests that need no game files | B |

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

- [ ] **Step 1: Prove the idea with one function.** Replace `__imp__XMsgStartIORequestEx` with `REX_HOOK_RAW`, as `src/xbox_live.cpp` replaces `XamUserGetSigninState`. `OriginalImport` finds the toolkit's own copy with `GetProcAddress` on the loaded `rexruntime` library (Windows) or `dlsym(RTLD_NEXT, name)` (Linux).
- [ ] **Step 2:** Build, run, and open the online menu. Expected: the original is found and its call count goes up.
- [ ] **Decision:** if the original can't be found, stop. Port the `live_hooks` table from Dwreckgg's toolkit fork into our own fork of the toolkit instead, and update this plan.
- [ ] **Step 3:** Cover the rest the same way: `XMsgInProcessCall`, `XMsgStartIORequest`, `XMsgCancelIORequest`, `XamUserGetXUID`, `XamUserGetName`, `XamSessionCreateHandle`, `XamSessionRefObjByHandle`, `XNotifyGetNext`, and `NetDll_` + `XNetStartup`, `XNetGetTitleXnAddr`, `XNetXnAddrToInAddr`, `XNetInAddrToXnAddr`, `XNetRegisterKey`, `XNetUnregisterKey`, `XNetCreateKey`, `XNetConnect`, `XNetGetConnectStatus`, `XNetQosListen`, `XNetQosLookup`, `XNetQosRelease`, `XNetGetEthernetLinkStatus`, `socket`, `bind`, `sendto`, `recvfrom`, `WSASendTo`, `WSARecvFrom`, `closesocket`. Also log calls to the three functions already replaced in `src/xbox_live.cpp`.
- [ ] **Step 4:** Write the log to `logs/live_calls.log`, 20,000 lines at most. If it can't be opened, write one warning to the normal log and carry on.
- [ ] **Step 5:** Run with `online_log_calls = false`. Expected: no log file, and an offline match plays as in Task 1.
- [ ] **Step 6:** Commit: `feat(online): log the game's Xbox Live calls`.

### Task 4: Record what the game asks for (Track A, needs Task 3)

**Files:** Create `docs/online/live-calls.md`

- [ ] **Step 1:** With the log on, do each of these in a fresh run: open the online menu; create a player match; search for a player match; start a ranked search; leave a lobby.
- [ ] **Step 2:** For each action, list the calls in order, what the toolkit answered, and the point where the game gave up.
- [ ] **Step 3:** Mark each call: works, must be answered, or not needed for a two-player match.
- [ ] **Step 4:** Commit. This file is the input for Part 2, "two copies on one PC".

### Task 5: Compare memory snapshots (Track B, needs no game files)

**Files:** Create `scripts/mem_diff.py`, `tests/test_mem_diff.py`

**Interfaces:**
- Snapshot file format: 8 bytes `SF3SNAP1`, then for each region a big-endian `u32` address, a big-endian `u32` length, and that many bytes.
- Produces: `load_snapshot(path) -> dict[int, bytes]` and `find_toggles(snaps: list[dict[int, bytes]], states: list[int]) -> list[tuple[int, dict[int, int]]]`, giving an address and the byte seen for each state.

- [ ] **Step 1: Write the failing tests**

```python
A = {0x1000: bytes([5, 1, 9])}
B = {0x1000: bytes([6, 0, 9])}
C = {0x1000: bytes([7, 1, 9])}

def test_keeps_only_bytes_that_follow_the_switch(self):
    self.assertEqual(find_toggles([A, B, C], [1, 0, 1]), [(0x1001, {1: 1, 0: 0})])

def test_rejects_different_layouts(self):
    with self.assertRaisesRegex(ValueError, "different memory layout"):
        find_toggles([A, {0x1000: b"\x00"}], [1, 0])

def test_needs_both_states(self):
    with self.assertRaisesRegex(ValueError, "at least two states"):
        find_toggles([A, C], [1, 1])
```

- [ ] **Step 2:** Run `python -m unittest tests.test_mem_diff -v`. Expected: import error.
- [ ] **Step 3:** Implement both functions, and a command line: `python scripts/mem_diff.py on1.snap=1 off1.snap=0 on2.snap=1`. Print the count, then the first 200 addresses in hex.
- [ ] **Step 4:** Run the command from Step 2. Expected: `OK`.
- [ ] **Step 5:** Commit: `feat(rules): compare memory snapshots`.

### Task 6: Snapshot button (Track B, needs Task 1)

**Files:** Create `src/rules/mem_snapshot.h`, `src/rules/mem_snapshot.cpp`. Modify `src/settings.cpp` (Advanced section), `CMakeLists.txt`, `.gitignore` (add `*.snap`).

**Interfaces:**
- Produces: `bool SaveSnapshot(const std::filesystem::path& file, std::string* error);`

- [ ] **Step 1:** Save the game image's writable sections and its committed heap pages, in the Task 5 format.
- [ ] **Step 2:** Add an F4 Advanced button, **Save memory snapshot**, that writes `snapshots/<number>.snap` and shows the file name or the error.
- [ ] **Step 3:** Take two snapshots without touching anything and load them with `load_snapshot`. Expected: both load with the same regions.
- [ ] **Step 4:** Commit: `feat(rules): save memory snapshots`.

### Task 7: Find ground parry (Track B, needs Tasks 5 and 6)

**Files:** Create `docs/online/dip-switches.md`

- [ ] **Step 1:** In the dip switch menu, save snapshots with ground parry on, off, on, off. Compare all four.
- [ ] **Step 2:** Repeat after a restart and keep the addresses found both times.
- [ ] **Step 3:** Change ground parry once more and check the remaining addresses follow it.
- [ ] **Step 4:** Repeat with guard and forward dash. Settings close together point to one block; write down its start, its order and the values.
- [ ] **Step 5:** Commit. This file is the input for the match rules plan.

---

## What comes next, and why it isn't here

| Part | Needs |
|------|-------|
| 2. Two copies on one PC finish a match | Task 4's list of calls |
| 3. Join codes and playing over the internet | Part 2 |
| 4. Match rules: screen, Accept, sync, checksum | Task 7's addresses, and Part 2 |
