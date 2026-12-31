# The Vibrant Imaginary and Toxic Frontiers

![Hmmm](./resources/alice_and_julie.jpg)

## RTX Remix patches rationale for fakk2/alice and idtech3 in general
Point your agent at this file: [remix patches rationale](./resources/remix_patches_rationale.md).

## RTX Remix Tips & Configuration

- **Flashlight:** Bind any key in the console or `autoexec.cfg`:
  ```
  bind f rmx_flashlight_toggle
  ```
- **Sky auto-detection:** Enable sky auto-detection in the Remix menu (`Alt+X`). For Alice, mark the starry sky texture as Ignored.
- **Lights & per-map rtx.conf settings:**
  - `kdrive_customise.ini` has a section `[rtxconf.<mapname>]` where you can change rtx.conf settings per map. When you want to change something, goto `[rtxconf.default]` add the default value (gets applied for every other map), and in the mapname section add your custom value.
  - Dynamic light / corona radiance, flashlight cone settings, are customisable via Alt + C menu
- **Vertex colors (`r_novertex_colors`):** Defaults to `0` (not enabled in `autoexec.cfg`). Set `r_novertex_colors 1` in the console or `autoexec.cfg` to strip baked vertex lighting RGB on 3D geometry while keeping 2D UI, waveforms, fog, and vertex alpha.
