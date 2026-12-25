# Plan: Build Invaders on Raspberry Pi 5 (ARM64)

## Goal
Make Invaders configure, compile, and run on the Raspberry Pi 5 (Debian 13,
aarch64) using the existing `Debug Build (Raspberry Pi)` and
`Release Build (Raspberry Pi)` VS Code tasks, without changing x86/Windows
behavior or performance.

## Findings
- The Pi 5 is ARM64 (`aarch64`). The missing pkg-config modules
  (`wayland-client`, `wayland-cursor`, `alsa`) were fixed by installing
  `libwayland-dev` and `libasound2-dev` (plus `libwayland-bin` and
  `libffi-dev`).
- `.vscode/tasks.json` already runs the Pi tasks with
  `cmake --build . --parallel 3` (and `--parallel 3` for release). Running that
  exact command launched 3 concurrent compiler jobs, so the task is parallel.
  The build stops early because of the compile error below.
- Build error:
  `library/sound/mixengine.cpp:23: fatal error: xmmintrin.h: No such file or
  directory`. The file includes the x86 SSE header unconditionally and uses
  SSE intrinsics unguarded in two places:
  - `CMixEngine::mixFrames()`: the matched-channel-count mixing loop
    (`__m128`, `_mm_set1_ps`, `_mm_loadu_ps`, `_mm_mul_ps`, `_mm_add_ps`,
    `_mm_storeu_ps`).
  - `CMixEngine::mixCallback()`: the final clamp-to-[-1, 1] loop
    (`_mm_max_ps`, `_mm_min_ps`).
- `library/common/matrix.h` already guards its SSE usage behind
  `#if defined(__x86_64__) || defined(_M_X64) || defined(__SSE__)`, so
  `matrix.cpp` already falls back to scalar on ARM. Third-party headers
  (`minimp3`, `dr_flac`, `stb_image`, `vk_mem_alloc`) have their own guards.
- More ARM64-only build errors may appear after `mixengine.cpp` compiles; they
  will be found by rebuilding and handled in the same phase.

## Suggestions
- Start with a scalar fallback on non-x86: guard the SSE include and the two
  SSE blocks with the same x86/SSE condition already used by `matrix.h`, and
  let the existing scalar remainder loops handle the whole buffer on ARM.
  This is the smallest, safest change and keeps the x86 path untouched.
- Add an NEON path only if audio mixing on the Pi is shown to need it. It can
  mirror the two SSE loops with `float32x4_t` and keep the scalar remainder
  and x86 path as-is.
- Do not change the Pi task's `--parallel 3` unless a different core count is
  wanted (the Pi 5 has 4 cores; `--parallel 3` leaves one core for the system).

## Phases
Each phase ends with testing and Howard's review; he commits before the next
phase starts.

### Phase 1: ARM-compatible `mixengine.cpp` (build and run on Pi)
- Add an architecture guard in `library/sound/mixengine.cpp` (x86/SSE
  detection matching `matrix.h`); include `<xmmintrin.h>` and compile the SSE
  mixing and clamping loops only when SSE is available.
- Keep the scalar loops for non-x86 (and as the remainder on x86).
- Update the comments that say mixing/clamping always use SSE so they match
  the guarded behavior.
- Rebuild Debug on the Pi with the existing `Debug Build (Raspberry Pi)` task
  and fix any further ARM64 compile errors that surface.
- Testing: full Debug build on the Pi; run Invaders on the Pi and confirm
  audio mixes, clamps, and does not distort; confirm the x86 build still
  compiles the SSE path.

### Phase 2 (optional): NEON mixing and clamping path
- Add an ARM NEON guarded path (`<arm_neon.h>`, `__ARM_NEON`) for the two
  loops: `vld1q_f32`/`vst1q_f32`, `vmlaq_f32` or `vfmaq_f32` for mixing,
  `vmaxq_f32`/`vminq_f32` for clamping; keep scalar remainder.
- Testing: compare output against the scalar path (same samples, within float
  tolerance), build and run on the Pi, confirm x86 still uses SSE.

### Phase 3 (optional): Raspberry Pi build task tuning
- Only if requested: change the Pi tasks in `.vscode/tasks.json` to use
  `$(nproc)` or `--parallel 4` instead of `--parallel 3`; otherwise leave as-is.

## Open Questions
1. Implement Phase 1 only (scalar fallback), or Phase 1 plus Phase 2 (NEON)
   now?
2. Should the Pi tasks keep `--parallel 3`, or use all 4 cores
   (`cmake --build . --parallel $(nproc)`)?
3. For the guard naming, is a local macro in `mixengine.cpp` acceptable, or
   should the x86/SSE detection move to a shared common header used by both
   `matrix.h` and `mixengine.cpp`?
