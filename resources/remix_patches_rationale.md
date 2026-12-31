# RTX Remix Renderer Patches — Rationale & Porting Guide

This document explains **why** each RTX Remix renderer change in `vibrant` exists, and lists the Remix-related fixes **already built into `hazardkdrive` (`kdrive`)** that would also need to be ported if targeting a different id Tech 3 engine.

---

## 1. Patches (`resources/patches/`) & Standalone Sources (`src/`)

### 1.1 `r_vertexLight 2` (`0001` + `src/tr_rmx_shade.c`)
- **Problem:** Stock id Tech 3 `r_vertexLight 1` collapses *every* multi-stage shader down to a single stage, which breaks terrain blends, decals, and multi-layer materials.
- **Solution:** Mode `2` (`R_RmxVertexLightingRemoveLightmaps`) strips only lightmap stages while preserving all other stages (including terrain blends). Because RTX Remix replaces baked lighting with path-traced lighting, removing lightmaps cleanly avoids dark/double-lit surfaces without destroying material layering.

### 1.2 Remix Shader Stage Options & GPU UV Transforms (`0002` + `src/tr_rmx_shade.c`)
- **`r_gpu_uv_transform 1`**: Stock id Tech 3 animates `scroll`, `scale`, `offset`, `rotate`, `stretch`, and `transform` by modifying vertex UVs on the CPU every frame. Rewriting vertex buffers every frame changes Remix's geometry hash, breaking material overrides, temporal denoising, and motion vectors. Moving affine texmods to the OpenGL `GL_TEXTURE` matrix keeps vertex buffers static while preserving texture animation.
- **`r_turbulentTextures` (`0` off / `1` CPU / `2` GPU emulation) + `r_turbulentScale` / `r_turbulentShear`**: CPU turbulence warps every vertex's UVs per frame (same geometry-hash churn). Mode `0` disables turbulence; mode `2` emulates water/lava wobble through the `GL_TEXTURE` matrix so vertex data remains static.
- **`r_environmentMapping 0`**: Environment-mapped UVs are view-dependent and change every frame. Falling back to the surface's base diffuse UVs keeps mesh hashes stable, while Remix handles real reflections via ray tracing.
- **`r_novertex_colors 1`**: Neutralizes baked vertex lighting RGB to white on 3D world/model geometry (while preserving 2D UI, waveform color animations, fog passes, and vertex alpha) so baked vertex shadows don't darken Remix's path-traced lighting.

### 1.3 Vertex Normals & Per-Batch Normal Smoothing (`0003` + `src/tr_rmx_normals.c`, `src/normal_smoothing.cpp/.h`)
- **Problem:** Stock id Tech 3 only copies vertex normals when a shader explicitly requires them (e.g. environment mapping or sphere lighting) and does not submit `glNormalPointer` to the fixed-function pipeline.
- **Solution:** Always populate normals for brush faces, triangle soups, and curve grids; track per-batch normal validity so `GL_NORMAL_ARRAY` is only enabled when every vertex in the batch has a real normal (disabling it for sprites, fonts, sky, and beams); and optionally smooth faceted brush/triangle normals across shared vertices (`rmx_normals_smooth`, `rmx_normals_smooth_mode`, `rmx_normals_debug`).

### 1.4 `r_skyportal_nocull 1` Default (`0004`)
- Sets `hazardkdrive`'s existing `r_skyportal_nocull` cvar default to `1` so the skybox portal is always rendered out of the box (see Section 2.1).

### 1.5 QindieGL Remix Front End (`0005` + `src/tr_rmx.c`, `src/qindie_rmx.h`)
- **Camera matrix & player pose (`qind_mat_preferred_address`, `rmx_setplayerpos`)**: Tells QindieGL which `glLoadMatrixf` buffer holds the true 3D view matrix (`backEnd.view.worldModelMatrix`) and sends player origin and forward vector each 3D scene for Remix's camera and flashlight.
- **Dynamic lights & coronas (`rmx_dynamiclight`, `rmx_coronas`)**: Forwards engine dynamic lights, corona/lens-flare entities (`renderfx & 0x8`), flame shaders (`km_flame`, `bw_flame`), and spark sprites (`sparkparticle`) to `rmx_light_add` as real Remix point lights.
- **Map load notification (`rmx_begin_loading_map`)**: Notifies QindieGL/Remix when a new map loads so per-map state/configs can reset.
- **UI marker draw**: Remix switches to its 2D UI pass after the first orthographic, no-depth-write draw of a frame. Emitting a small 2D marker quad right before the first HUD `RE_RenderScene` ensures 3D HUD elements are categorized as UI and world draws stay in the 3D scene.
- **Flashlight (`rmx_flashlight_toggle`)**: Toggles Remix's attached flashlight via QindieGL (`rmx_flashlight_enable(-1)`) and plays a game-specific switch sound (branched on `com_game`).
- **Clean fallback**: All QindieGL function pointers default to typed no-op stubs, so the renderer still runs cleanly without QindieGL (and builds safely on Linux).

### 1.6 Build Integration (`0006`)
- Adds the `src/*` Remix files to `renderer/renderer.vcxproj`. (`wscript` already globs `renderer/*.c` and `renderer/*.cpp`.)

---

## 2. Remix Fixes Already Built Into `hazardkdrive` (`kdrive`)

If porting these patches to a different id Tech 3 engine that does **not** descend from `hazardkdrive`, the following fixes will also need to be ported:

1. **Always render the sky portal (`r_skyportal_nocull` in `renderer/tr_sky_portal.cpp`)**
   - Stock engines skip `R_Sky_Render()` when no sky portal surfaces are visible or all test offscreen. Remix uses the skybox to cast skylight and reflections into the scene even when the player isn't looking at the sky, so `r_skyportal_nocull 1` forces the sky portal pass to run every frame.

2. **Sky portal ignores `r_novis 1` and keeps real PVS (`R_MarkLeaves` in `renderer/tr_world.c`)**
   - Remix setups typically run with `r_novis 1` (and `r_nocull 1`) so offscreen rooms still cast shadows, bounce light, and appear in reflections.
   - Without guarding `r_novis` with `!tr.renderingSkyPortal`, `R_MarkLeaves` would mark the entire main level visible during the skybox portal pass and draw the whole map from the skybox origin. Keeping real PVS for the sky portal pass prevents this.

3. **Stable / deterministic draw-surface sorting (`STABLE_QSORTFAST` in `renderer/tr_main.c`)**
   - Stock id Tech 3's `qsortFast` is an unstable quicksort, causing surfaces with equal sort keys to swap draw order from frame to frame. `hazardkdrive` tie-breaks equal keys by surface address so draw submission order stays deterministic for Remix.

4. **Growable TIKI surface record arena (`R_AllocTikiSurfRecord` in `renderer/tr_mesh.c`)**
   - Stock Alice/FAKK2 used a fixed 2,048-entry `tess_surfaces` ring buffer that wrapped and corrupted queued TIKI draws on dense frames (especially under `r_novis 1` / `r_nocull 1`). `hazardkdrive` replaces this ring with a growable per-frame arena.
