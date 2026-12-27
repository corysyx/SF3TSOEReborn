# Status

Read this first. It is how the two of us, and our Claudes, stay in step.

- **What we're making:** `docs/superpowers/specs/2026-12-27-online-match-rules-design.md`
- **What to do now:** `docs/superpowers/plans/2026-12-27-online-1-build-and-find.md`

## Rules

1. Work on your own branch from `online`: `online-calls` (Track A) or `dip-switches` (Track B).
2. Update the table below in the same commit as the work.
3. Merge into `online` only when that task's checks pass.
4. Never commit game files, `assets/`, `generated/`, `.snap` files or a built game. This repository is public.

## Tasks

| Task | Track | Who | State |
|------|-------|-----|-------|
| 1. Baseline build | Both | Both | Waiting for the Xbox 360 game files and title update |
| 2. Log lines | A | | Not started (needs no game files) |
| 3. Intercept Live calls | A | | Needs task 1 |
| 4. Record the calls | A | | Needs task 3 |
| 5. Compare snapshots | B | | Not started (needs no game files) |
| 6. Snapshot button | B | | Needs task 1 |
| 7. Find ground parry | B | | Needs tasks 5 and 6 |

## Build results

| PC | Windows | GPU | Offline match | Date |
|----|---------|-----|---------------|------|

## Notes and decisions

- 2026-12-27: Going with the original online and its rollback, using Dwreckgg's doa4-online as the main reference.
