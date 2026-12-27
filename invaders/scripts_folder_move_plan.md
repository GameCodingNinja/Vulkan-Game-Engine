# Move `data/objects/scripts/` to `data/scripts/` Plan

## Summary

Move each game workspace's script folder from under `data/objects/` to the
root of `data/`. Four workspaces have a `data/objects/scripts/` folder:
`gameTemplate`, `invaders`, `scriptInvaders`, and `scriptGameTemplate`.
`library/` has no `data/` folder; only its `AGENTS.md` mentions the old path
as an example. Every path that names the script folder is updated in the same
phase.

## Workspaces and files affected

- **Moved folders** (94 tracked files total):
  - `gameTemplate/data/objects/scripts/` (16 files) -> `gameTemplate/data/scripts/`
  - `invaders/data/objects/scripts/` (16 files) -> `invaders/data/scripts/`
  - `scriptInvaders/data/objects/scripts/` (41 files) -> `scriptInvaders/data/scripts/`
  - `scriptGameTemplate/data/objects/scripts/` (21 files) -> `scriptGameTemplate/data/scripts/`
- **Script list tables** (all `"data/objects/scripts/..."` entries become
  `"data/scripts/..."`, including `run/...` subpaths):
  - `gameTemplate/data/scripts/scriptListTable.lst`
  - `invaders/data/scripts/scriptListTable.lst`
  - `scriptInvaders/data/scripts/scriptListTable.lst`
  - `scriptGameTemplate/data/scripts/scriptListTable.lst`
- **C++ script list table path**:
  - `gameTemplate/source/state/startupstate.cpp`
  - `invaders/source/state/startupstate.cpp`
  - `scriptGameTemplate/source/game/game.cpp`
  - `scriptInvaders/source/game/game.cpp`
- **C++ path comments**:
  - `gameTemplate/source/state/statedefs.h`
  - `invaders/source/state/statedefs.h`
- **Docs**:
  - `gameTemplate/AGENTS.md`
  - `invaders/AGENTS.md`
  - `scriptGameTemplate/AGENTS.md`
  - `scriptInvaders/AGENTS.md`
  - `library/AGENTS.md` (line 83 example path)

No script contents or `#include`s reference the script folder path; script
files live in their group folders and use paths like
`data/objects/ai/...` for other data, which stay unchanged.

## Phase 1: Move scripts folder and update paths

### Implementation

1. Move each workspace's `data/objects/scripts/` folder to `data/scripts/`
   (working tree moves, no commit and no staging).
2. Update `scriptListTable.lst` in each workspace: replace every
   `data/objects/scripts/` prefix with `data/scripts/`.
3. Update the C++ `CScriptMgr::Instance().LoadListTableFromJSON(...)` path in
   each workspace to `"data/scripts/scriptListTable.lst"`.
4. Update the path comment in `statedefs.h` in `gameTemplate` and `invaders`.
5. Update `AGENTS.md` in all four workspaces and `library/AGENTS.md` to name
   `data/scripts/`.
6. Leave existing uncommitted user changes (`.gitignore`,
   `invaders/data/settings/settings.json`) untouched.

### Testing

- Verify all 94 tracked script files exist at the new paths and the old
  `data/objects/scripts/` folders are gone from the four workspaces.
- Run `git grep 'objects/scripts'` across the repo; only the historical plan
  documents in `scriptInvaders/` (see open questions) may remain.
- Build each of the four workspaces (incremental build of their existing
  build trees) to check the C++ path string edits compile cleanly.
- Launch or smoke-check each workspace where practical to confirm the
  `(main)`/`(state)` script groups load from `data/scripts/`.

### Review

Howard reviews and commits Phase 1 once testing passes.

## Suggestions

- Update the historical plan documents in `scriptInvaders/`
  (`invaders_port_plan.md`, `runstate_parity_plan.md`,
  `runstate_parity_plan.txt`) only if Howard wants old references changed;
  they record past work, so leaving them unchanged is recommended.
- Keep all four workspaces in one phase since the move is one atomic path
  change and they share the same pattern.

## Open questions

1. **Deletion approval:** the move removes these four old folders:
   `gameTemplate/data/objects/scripts/`, `invaders/data/objects/scripts/`,
   `scriptInvaders/data/objects/scripts/`, and
   `scriptGameTemplate/data/objects/scripts/`. Is it okay to delete them as
   part of the move?
2. Should the old path references in the historical `scriptInvaders/` plan
   documents be updated, or left as historical records? (Recommended: leave
   them unchanged.)
3. Is one phase across all four workspaces okay?
