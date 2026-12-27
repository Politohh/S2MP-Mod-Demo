# S2MP Mod v1.0.11 (Build 44)

Fixes a Steam startup crash (`0xc0000005` in `ntdll.dll` while waiting for the renderer to initialize) introduced in Build 43.

In Build 43, the Arxan integrity checksum stubs called `game_runtime::game_module()` (`GetModuleHandleW(L"s2x_mp64_ship.exe")`) from an unaligned stack (`sub rsp, 0x32` instead of 16-byte aligned), causing `ntdll!RtlDosApplyFileIsolationRedirection_Ustr` to fault on `movaps`. Build 44 fixes this by:

- Aligning `RSP` to 16 bytes with proper Windows x64 shadow space around `FixChecksum` and `adjust_integrity_checksum` in `src/ArxanPatches.cpp` (and fixing the `0x32` stack offset typo).
- Caching the game image bounds and executable text sections once during `ArxanPatches::init()` so live Arxan checks never invoke Windows loader APIs.

All Build 43 features remain included: Steam Multiplayer support, Xbox PC Game Pass support through S2x (`S2MP-GamePass.exe`), bundled FFmpeg for ProRes recording, CineBot, and `com_maxfps` up to 1000.

## Launch

Close WWII, then copy all extracted files and folders beside your game files. Steam: run **S2MP-Launcher.exe** and choose **Multiplayer**. Game Pass with S2x: copy into the **Content** folder and run **S2MP-GamePass.exe**. **F9 / Insert** opens the tools. FFmpeg is included. See [GAMEPASS-SETUP.txt](GAMEPASS-SETUP.txt) for the supported S2x runtime.
