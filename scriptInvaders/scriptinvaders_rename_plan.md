# Plan: Rename the Invaders Workspace to scriptInvaders

## Goal
Rename the workspace from `invaders` to `scriptInvaders`: the folder,
workspace file, CMake project/target/executable, editor/run paths, ignore
rules, Wine prefix path, and active documentation. Gameplay, scripts, data,
textures, sounds, shaders, library code, and the read-only JavaScript
reference project stay unchanged.

## Decisions (settled with Howard)
- Workspace folder: `invaders/` becomes `scriptInvaders/`.
- Workspace file: `invaders.code-workspace` becomes
  `scriptInvaders.code-workspace` (short naming style).
- CMake project, target, executable, and version variables use exact-case
  `scriptInvaders`:
  - `project(scriptInvaders)` and
    `scriptInvaders_VERSION_MAJOR`/`MINOR`.
  - Target `scriptInvaders` in `source/CMakeLists.txt`, producing
    `build/source/scriptInvaders` on Linux and
    `build/source/scriptInvaders.exe` on Windows.
  - `add_dependencies(scriptInvaders shaders)`.
- Wine prefix path uses lowercase `scriptinvaders`:
  `$HOME/.local/share/wineprefixes/scriptinvaders` (no old `invaders` prefix
  directory currently exists).
- Historical plan documents (`invaders_port_plan.md/.txt`,
  `runstate_parity_plan.md/.txt`) stay unchanged as historical records. The
  old "keep name invaders" decision in `invaders_port_plan.md` is superseded
  by this plan.
- Delete the stale generated build tree after the rename
  (`invaders/build/` becomes `scriptInvaders/build/`) and reconfigure fresh;
  Howard approved this deletion.
- The game is still Invaders: prose about the "JavaScript Invaders game", the
  external reference path
  `~/Development/javajcript-webgl-game-engine/invaders/`, the menu text
  "alien invaders", and the `invaders_port_plan.md` filename stay as they are.

## Reference inventory
- Folder name `invaders/`.
- Workspace file `invaders.code-workspace` (internal paths are relative, so
  only its filename changes).
- `CMakeLists.txt`: folder comments, `project(invaders)`,
  `invaders_VERSION_MAJOR`/`MINOR`, and
  `add_dependencies(invaders shaders)`.
- `source/CMakeLists.txt`: target `invaders` in `add_executable`,
  `target_link_libraries`, and `install(TARGETS ...)`.
- `.vscode/tasks.json`: debug/release/mingw executable and `.exe` paths, plus
  the two Proton `WINEPREFIX` paths.
- `.vscode/launch.json`: Linux, Raspberry Pi, and Windows program paths.
- `.vscode/c_cpp_properties.json`: uses `${workspaceFolder}`, so no edit.
- `.gitignore`: `/invaders/...` folder paths and the `invaders.sdf` /
  `invaders.VC.opendb` artifact names.
- `AGENTS.md`: title, `From invaders/` folder reference, Wine prefix, and
  `mingw/source/invaders.exe`; the JavaScript reference path and
  `invaders_port_plan.md` filename stay.
- `library/AGENTS.md`: active path `../invaders/data/shaders/pi5/` plus
  workspace-folder example `Invaders/`; game-name prose can stay.
- `data/objects/2d/menu/game_start.menu`: "alien invaders" is game text; no
  change.
- `mingw-w64.cmake`: no `invaders` references.
- Existing generated `build/` tree: moved with the folder, but its CMake cache
  holds the old absolute source path.

## Phase 1 — Rename workspace, build identity, and active references
Work from the repository root.

1. Close VS Code and any shell or agent session using the old folder as its
   working directory, then rename the folder from the repository root:
   `git mv invaders scriptInvaders` (or `mv invaders scriptInvaders`). Reopen
   the renamed workspace. Note that `git mv` stages the rename; no commit is
   made.
2. Rename `invaders.code-workspace` to `scriptInvaders.code-workspace` (its
   contents need no change).
3. Update CMake files:
   - `CMakeLists.txt`: folder comments, `project(scriptInvaders)`,
     `scriptInvaders_VERSION_MAJOR`/`MINOR`, and
     `add_dependencies(scriptInvaders shaders)`.
   - `source/CMakeLists.txt`: target `scriptInvaders` in
     `add_executable`, `target_link_libraries`, and `install(TARGETS ...)`.
4. Update `.vscode/tasks.json` and `.vscode/launch.json`:
   - executable paths to `build/source/scriptInvaders`,
     `build/source/Debug/scriptInvaders.exe`, `release/source/scriptInvaders`,
     `release/source/Release/scriptInvaders.exe`, and
     `mingw/source/scriptInvaders.exe` /
     `mingw-release/source/scriptInvaders.exe` as applicable.
   - both Proton `WINEPREFIX` paths to
     `$HOME/.local/share/wineprefixes/scriptinvaders`.
5. Update `.gitignore`:
   - `/invaders/...` folder paths become `/scriptInvaders/...`.
   - `invaders.sdf` and `invaders.VC.opendb` become
     `scriptInvaders.sdf` and `scriptInvaders.VC.opendb`.
6. Update active docs:
   - `AGENTS.md`: title (`# Vulkan Game Engine - Script Invaders`), build
     folder `From scriptInvaders/`, Wine prefix
     `$HOME/.local/share/wineprefixes/scriptinvaders`, and
     `mingw/source/scriptInvaders.exe`.
   - `library/AGENTS.md`: `../invaders/data/shaders/pi5/` to
     `../scriptInvaders/data/shaders/pi5/` and plan-location example
     `Invaders/` to `scriptInvaders/`.
7. Delete the stale generated build tree `scriptInvaders/build/` (formerly
   `invaders/build/`; ignored by git, contains only generated CMake cache and
   build outputs) and configure a fresh Debug build from `scriptInvaders/`:
   ```bash
   cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
   cmake --build build
   ```
   Any other existing generated trees on Windows or MinGW (`release/`,
   `mingw/`, `mingw-release/`) also need reconfiguring from the new folder;
   none exist in `invaders/` on this machine except `build/`.
8. Testing and review:
   - `git status --short` shows the expected folder/workspace-file renames
     and edits only, with no accidental build outputs or unrelated changes.
   - Repository-wide search leaves only intentional `invaders` references:
     the external JavaScript reference path, game text, historical plans, and
     game-name prose. No active `../invaders/` path, old executable path, old
     CMake target, or old `wineprefixes/invaders` path remains.
   - Linux Debug configure/build succeeds and produces
     `build/source/scriptInvaders`; old `build/source/invaders` is absent.
   - Smoke test from `scriptInvaders/`: run `./build/source/scriptInvaders`;
     startup loading, menus, run state, and clean quit work, and the load
     count is unchanged.
   - Open `scriptInvaders.code-workspace`; debug/release/Proton tasks and
     launch configurations resolve to `build/source/scriptInvaders` and
     `wineprefixes/scriptinvaders`.
   - If available, cross-configure/build MinGW and check
     `mingw/source/scriptInvaders.exe` (optional Proton run creates the new
     prefix on first use); Howard verifies the Windows MSVC build as usual.
   - Howard reviews and commits the phase.

## Suggestions
- Rename from the repository root and reopen tools afterward so relative
  workspace paths and `.vscode/${workspaceFolder}` resolve correctly.
- Do a clean reconfigure rather than hand-editing CMakeCache.txt; generated
  build trees embed absolute source paths and the target name.
- Because no `wineprefixes/invaders` directory exists, switching to
  `wineprefixes/scriptinvaders` requires no existing external data to move.
