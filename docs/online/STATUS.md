# Status

Read this first. It is how the two of us, and our Claudes, stay in step.

- **What we're making:** `docs/superpowers/specs/2026-12-27-online-match-rules-design.md`
- **What we know about the dip switches:** `docs/online/dip-switches.md`
- **What to do now:** `docs/superpowers/plans/2026-12-27-online-1-build-and-find.md`

## Rules

1. Work on your own branch from `online`: `online-calls` (Track A) or `dip-switches` (Track B).
2. Update the table below in the same commit as the work.
3. Merge into `online` only when that task's checks pass.
4. Never commit game files, `assets/`, `generated/`, `default.xex`, `default.xexp` or a built game. This repository is public.

## Tasks

| Task | Track | Who | State |
|------|-------|-----|-------|
| 1. Baseline build | Both | Both | Ready to start. Build without a title update |
| 2. Log lines | A | | Not started (needs no game files) |
| 3. Intercept Live calls | A | | Needs task 1 |
| 4. Record the calls | A | | Needs task 3 |
| 5. Rules data | B | Track B | Done on `dip-switches`, tests pass. Not merged into `online` yet |
| 6. Title update addresses | B | | Dropped, not needed |
| 7. Change a rule in a real match | B | | Needs task 1, and the 72 default bytes (see notes) |

## Build results

| PC | Windows | GPU | Offline match | Date |
|----|---------|-----|---------------|------|

## Notes and decisions

- 2026-12-27: Going with the original online and its rollback, using Dwreckgg's doa4-online as the main reference.
- 2026-12-27: `default.xex` checked, and it is the version the project expects. GGPO is in the game (`SF3NetMessage_GGPOMsg`).
- 2026-12-27: Found the dip switches and why they're ignored online: match setup uses the defaults unless offline.
- 2026-12-27: The game uses `XMsgStartIORequest`, not the `Ex` version. It also uses `WSAEventSelect`, `XNetRegisterKey`,
  `XNetConnect`, `XNetQosLookup`, `getsockname` and others that the toolkit leaves as empty placeholders.
- 2026-12-27 (Track B): `tests/host/CMakeLists.txt` now exists on `dip-switches`. Track A: add your test with one
  `add_host_test(...)` line instead of making a second file.
- 2026-12-27 (Track B): the notes don't give the values of the 24 bytes that aren't switches. **Whoever has `default.xex`:
  please read the 72 bytes at `0x820FF828`.** Needed before Task 7. See "Still to do" in `dip-switches.md`.
- 2026-12-27 (Track B): **check before pushing any branch.** `.github/workflows/ci.yml` runs on every push. If this
  repository has the game file secret set, it builds the game and uploads it as a workflow artifact, which breaks rule 4.
  Until that's settled, Track B puts `[skip ci]` in its commit messages.
- 2026-12-27: Building without a title update. The one we have fits the game, but isn't the one this project was made for.
- 2026-12-27: Fixed `scripts/extract_tu.py`, which picked the wrong file when an update holds a data file bigger than the patch.
