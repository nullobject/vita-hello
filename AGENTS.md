# AGENTS.md

Instructions for AI coding agents working on `vita-hello`, a PlayStation Vita homebrew app built with C, VitaSDK, and `vita2d`.

## Environment & Toolchain

- **SDK:** VitaSDK installed at `/opt/vitasdk` (overridable via the `VITASDK` environment variable). `CMakeLists.txt` automatically selects `${VITASDK}/share/vita.toolchain.cmake` or `/opt/vitasdk/share/vita.toolchain.cmake`.
- **Emulator:** `vita3k` (`/usr/bin/vita3k`), with VitaFS at `~/.local/share/Vita3K/Vita3K`.
- **Title ID:** `VTHL00001` (`Vita Hello World`).

## Common Commands

```bash
# Configure (first time or after moving/cleaning build/)
cmake -B build

# Build ELF, eboot.bin (SELF), and vita_hello.vpk
cmake --build build

# Build and launch directly in Vita3K (headless SDL window, no GUI installer)
cmake --build build --target run

# Build and hot-deploy to a real PS Vita running vitacompanion (1.12+)
# (Auto-promotes on first deploy; overwrites only eboot.bin on subsequent runs)
VITA_IP=<vita-ip> cmake --build build --target deploy
```

## Project Layout

- `CMakeLists.txt` — VitaSDK CMake build (`vita_create_self`, `vita_create_vpk`), `run` (Vita3K) and `deploy` (real Vita) custom targets.
- `src/main.c` — Application entry point, `vita2d` render loop, and `SceCtrl` input handling.
- `build/` — Generated build artifacts (`eboot.bin`, `vita_hello.vpk`); do not commit.

## PS Vita Development Notes

- **Display resolution:** `960x544` (native Vita screen).
- **`vita2d` linking:** Linking `libvita2d` on current VitaSDK requires `SceAppMgr_stub` (which provides `sceSharedFb*` and `sceAppMgrGetBudgetInfo`) in addition to `SceDisplay_stub`, `SceGxm_stub`, `SceSysmodule_stub`, `ScePgf_stub`, and `SceCommonDialog_stub`.
- **Cleanup order:** Always call `vita2d_wait_rendering_done()` before freeing `vita2d` resources (textures, fonts/PGF) and calling `vita2d_fini()`, then exit cleanly with `sceKernelExitProcess(0)`. Freeing textures while a frame is still in flight on the GPU will trigger a "GPU Driver detects GPU Crash" on real hardware.
- **Fast iteration:**
  - In Vita3K, `--target run` unzips `build/vita_hello.vpk` into `~/.local/share/Vita3K/Vita3K/ux0/app/VTHL00001/` and runs `vita3k --frontend sdl -r VTHL00001`.
  - On real hardware, only reinstall the `.vpk` when `param.sfo`, LiveArea assets, or bundled files change; code-only updates only need `eboot.bin` replaced via `--target deploy`.
  - When verifying headless/automated builds in Vita3K, prefer `timeout 3 vita3k --frontend sdl -r VTHL00001` (or checking exit/logs) rather than leaving an emulator window open.
