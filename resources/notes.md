# Vibrant / Hazard K-Drive RTX Remix Notes

## TODOs

- **FAKK2 flashlight toggle sound (`src/tr_rmx.c`, `R_RmxFlashlightToggle_f`):**
  - Currently `rmx_flashlight_toggle` checks the `com_game` cvar (`Q_stricmp(game->string, "fakk") == 0`):
    - Alice plays `sound/ambience/special/padlock1.wav`.
    - FAKK2 has an empty branch (`TODO`) waiting for a suitable FAKK2 switch/click `.wav` path.
- **FAKK2 flame / spark shaders (`src/tr_rmx.c`, `R_RmxAddDrawSurf` / `R_RmxDrawSprite`):**
  - Currently emits `LIGHT_CORONA` for Alice's `textures/special/km_flame` and `textures/special/bw_flame` shaders, and `LIGHT_DYNAMIC` for `sparkparticle` sprites.
  - When testing FAKK2 with Remix, check whether any FAKK2 flame/torch shaders or spark sprites should be added alongside these.

## Integration Layout (`resources/patches/` + `src/`)

In CI, after cloning `hazardkdrive` (`kdrive`):

1. Apply all patches in `resources/patches/` in order (thin diffs touching only existing upstream files — see [remix_patches_rationale.md](remix_patches_rationale.md) for why each change exists):
   - `0001-renderer-add-r_vertexLight-2-to-strip-lightmaps-whil.patch` — `r_vertexLight 2` strips lightmaps while keeping terrain blend passes (`renderer/tr_shader.c`).
   - `0002-renderer-add-Remix-shader-stage-options-and-GPU-UV-t.patch` — cvar-gated branches in `tr_shade.c`, `tr_shade_calc.c`, `tr_init.c`.
   - `0003-renderer-add-Remix-vertex-normals-and-per-batch-norm.patch` — normal tracking & smoothing call sites in `tr_surface.c`, `tr_shade.c`, `tr_shade_calc.c`, `tr_animation.c`, `tr_sky.c`, `tr_init.c`.
   - `0004-renderer-default-r_skyportal_nocull-to-1-for-Remix.patch` — defaults `r_skyportal_nocull` to `1` (`renderer/tr_init.c`).
   - `0005-renderer-add-QindieGL-Remix-front-end-lights-camera-.patch` — QindieGL binding & lifecycle/light/camera/sprite call sites in `win_qgl.c`, `tr_init.c`, `tr_cmds.c`, `tr_scene.c`, `tr_bsp.c`, `tr_main.c`, `tr_sprite.c`.
   - `0006-build-add-Remix-renderer-files-to-renderer.vcxproj.patch` — wires the new Remix files into `renderer/renderer.vcxproj` (`wscript` already globs `renderer/*.c` and `renderer/*.cpp`).
2. Copy `src/*` into `<kdrive>/renderer/`:
   - `tr_rmx.h`, `tr_rmx.c`, `tr_rmx_shade.c`, `tr_rmx_normals.c`, `normal_smoothing.h`, `normal_smoothing.cpp`, `qindie_rmx.h`.
