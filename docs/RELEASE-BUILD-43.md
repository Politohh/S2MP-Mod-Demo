# S2MP Mod v1.0.10 (Build 43)

Adds Game Pass support through S2x with a dedicated launcher. Game addresses and CineBot's executable check now use the mapped WWII module, while window registration uses the S2x host. The launcher waits for the real game window and checks the supported runtime before loading the mod.

The S2x route skips the incompatible Arxan, internal-console and Lua/asset-loader initialization. The cinematic menu and recording tools remain enabled. Right Mouse + F spawns CineBots without relying on the disabled internal console.

This build uses Build 40 as its baseline. Builds 41 and 42's custom-demo changes are not included. Automatic recording and menu input behaviour retain their Build 40 defaults.

## Launch

Close WWII, then copy all extracted files and folders beside your game files. Steam: run **S2MP-Launcher.exe** and choose **Multiplayer**. Game Pass with S2x: copy into the **Content** folder and run **S2MP-GamePass.exe**. **F9 / Insert** opens the tools. FFmpeg is included. See [GAMEPASS-SETUP.txt](GAMEPASS-SETUP.txt) for the supported S2x runtime.
