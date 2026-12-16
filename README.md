# X-Ray 1.0 for Xbox 360

This project is a **port of X-Ray 1.0 for the Xbox 360 console**. It supports **S.T.A.L.K.E.R.: Shadow of Chernobyl v1.0006** and should support some simple mods. English and Russian languages have been tested. Other languages should work with compatible game files.

**The game has been tested and is playable from start to finish**. Some performance issues exist and can be noticeable in populated areas. Performance typically ranges from 20 to 40 FPS but can occasionally fall outside this range. The game also stutters when reading data from storage, which means that a faster drive can give you better results.

**You need your own copy of the classic PC game** (I tested the GOG edition of version 1.0006). **The Enhanced version will not work!** This repository contains the engine source, Xbox 360 settings and tools for preparing the game files. It excludes game archives, saves and Microsoft development tools.

All my tests were performed on an Xbox 360 E Corona with ABadAvatar and Aurora. Xenia Canary is also used for quick tests

## Features of the port
1. **The game and engine modules are built into a single XEX file.** The readers convert little-endian PC data for the big-endian Xbox CPU as they load it. This means that the original data works without changing its format. The only exceptions are performance optimizations for Lua scripts and some engine optimizations to decrease memory usage. Some changes to the UI, localization and game logic were also made to improve performance and stability.

2. **The only supported renderer is R1 with static lighting at 1280 × 720, using the Xbox 360 graphics APIs.** To reduce memory usage, the game now loads geometry in chunks using a system called XCell. When you load a level for the first time, the engine creates an XCell cache by dividing the level geometry into chunks, whereas the PC version loads all the geometry at once. The engine also uses fog to hide unrendered geometry, which can reduce the player's viewing distance. The fog distance is configured individually for each level. Some levels also have a reduced A-Life online simulation radius to improve performance and reduce memory usage. Overall, these changes improve performance and reduce memory usage at the cost of a shorter draw distance and more frequent storage reads. Underground levels are loaded without XCell because they are small enough to fit in the console's memory.

3. **Texture quality depends on the level**

4. **New settings and QoL features, such as:**
- **Toggleable auto-aim**. It's very simple, but it works.
- **FPS and memory counter**
- **FXAA** - It can decrease average FPS by 15-20%, so it is intended for experimental use only
- **Rebindable controls for gamepad buttons** (support both short and long button presses)
- **FOV slider**
- **D-Pad in the UI**
- **Working console** (Press Back in menu and A to enter commands)

5. You can still use both the gamedata archive and folder, which allow you to mod your game. New engine features have separate configuration files, allowing you to adjust settings such as the XCell draw distance.

## Installation for Xbox 360 with homebrew access (JTAG, RGH or ABadAvatar)
### [Video guide here](https://www.youtube.com/watch?v=SmK9mT2SnWs)
1. Get an original copy of the game, version **1.0006**. The GOG edition has been tested. The CD and Steam editions should work, but have not been tested. Do not use the Enhanced Edition.
2. [Download the latest release](https://github.com/larn503/xray_x360/releases) or build it yourself. If you don't see your language in the release, just use any you want, the difference only in credits (or you can build gamedata yourself and prepare_game.py will patch credits).
3. Extract the files from the archive to your USB drive (you can also move them to an HDD later). **The GOD package is not supported and should not work.**
4. Get all gamedata archives from the original game and place them on your USB drive (gamedata.db0 ... gamedata.dbd)
The game folder should look like this:

```text
SoC/
├── default.xex
├── application_boot_fs.ltx
├── gamedata.db0 ... gamedata.dbd
├── gamedata/
├── data/
│   └── bootstrap.ltx
├── captures/
└── logs/
```
5. Insert the USB drive into your Xbox and launch the default.xex file through Aurora. You can skip the intro by pressing the Start button

### **Keep atleast 3 GB free on your drive for levels cache!!!**

**[Check here for the default control scheme](Control%20Scheme.md)**


## Known issues
- The game can run out of memory during long sessions or on demanding levels. Save regularly and keep several save slots.

- The first visit to an XCell-enabled level may take longer while the engine builds its geometry cache in data/cells/. Later visits reuse valid cache files. The engine rebuilds missing or incompatible caches.

- Performance can vary significantly depending on the situation. Sometimes it can drop to around 10 FPS, while at other times it can reach nearly 60 FPS.

- Typical X-Ray crashes can still occur.

If you encounter any errors or repeated crashes, open an issue describing the problem or attach the relevant logs.

## Build requirements and tools I use

- Windows + Python 3.11. The build scripts use the standard library. A short source path such as `D:\xr360` helps with legacy tool path limits.

- Visual Studio 2010 for work in the solution. 

- Xbox 360 XDK 21256.3. Set `XEDK` to its root. The build uses the tools in `bin\win32` and libraries in `lib\xbox`

- Original gamedata archive or folder.  

- Xenia Canary for quick tests with allow_game_relative_writes = true and readback_resolve = "full"

- XBDM for testing on a physical console. I use XBDM for file transfers and automated testing on a physical Xbox 360.

## Build

### Build the executable

Open PowerShell in the folder containing `build_release.py`. If the XDK installer has already set `XEDK`, skip the first line. Otherwise, adjust the path to your installation.

```powershell
$env:XEDK = "C:\Program Files (x86)\Microsoft Xbox 360 SDK"
python -B .\build_release.py --check
```

The check verifies the XDK tools, title metadata, [412 bundled files](release/prerequisites.json) and the compilation inputs. If a hash differs, check your source revision and line endings. Once the check passes, build the Xbox 360 Release executable.

```powershell
python -B .\build_release.py --jobs 6
```

The finished executable is **`out\default.xex`**. Compiler logs, object files, libraries and the intermediate `player.exe` stay in `build\` on your PC. You can delete `build\` after the build finishes. Keeping it saves time on subsequent builds.

To recompile only affected files and link a new XEX, run

```powershell
python -B .\build_release.py --jobs 6 --incremental
```

**Visual Studio alternative.** Open [XRayXenon.sln](XRayXenon.sln) with `XEDK` set, select **Release | Xbox 360** and build the solution. Both workflows use the same Python script. 

### Prepare a playable folder

Use all 14 original archives from one installation of **Shadow of Chernobyl 1.0006** (classic PC edition). Keep them packed. In the same PowerShell window, replace `D:\SoC` with the folder that contains `gamedata.db0` through `gamedata.dbd`.

```powershell
Copy-Item -Path "D:\SoC\gamedata.db[0-9a-d]" -Destination ".\out"
python -B .\prepare_game.py ".\out"
```

Wait for both `PASS` and `Prepared`. If you see `Still needed to play`, copy the listed files into `out\` before launching. The tool reads 12 original XML and Lua files from the archives, applies the port changes and installs 25 files. It checks 22 files against the reference hashes, compares the credits with the original localized XML and installs two startup files.

If the archives are already on your Xbox drive, skip the copy step and use the two-path command instead. It reads the archives in the first folder and writes the generated files to the second. It leaves the archives in place, so the reminder to copy them is expected.

```powershell
python -B .\prepare_game.py "D:\SoC" ".\out"
```

A clean unpacked folder containing `config/` and `scripts/` also works as the first argument. The game still needs the original archives at runtime.

## Modding notes
You can modify the configuration files and Lua scripts if you want, but I can't guarantee full compatibility with your changes.

**If you plan to modify or replace any scripts or configs that contain fixes from the port, [check this page](Gamedata%20Changes.md)**

**Start with a verified installation.** The preparation script checks the game files against [known hashes](release/overlay.json). Apply mods to the generated game folder after that check. Loose files in `gamedata/` override matching files in the archives. Merge changes to scripts and UI files that the port already modifies. Preserve their original encoding and line endings.

**Tune each level separately.** Edit the installed `gamedata/config/xbox360_cells.ltx`. The [shipped profile](runtime/gamedata/config/xbox360_cells.ltx) uses level directory names as section names. XCell is off by default for unlisted levels. To enable it on a custom level, add a section such as the following.

```ini
[my_level]
enabled = true
radial_fog = true
```

Small levels can work without XCell, but large open levels can cause the game to run out of memory even before they are completely loaded.

The section inherits these defaults unless you override them.

| Setting | Default | Effect |
| --- | ---: | --- |
| `cell_m` | 24 | Width of each square geometry cell in metres. |
| `radius_m` | 148 | Radius in metres for loading cells into RAM. |
| `radius_visible_m` | 148 | Radius in metres for displaying and fading cell geometry. Keep it within the loading radius. |
| `fog_end_m` | 140 | Distance in metres where the fog reaches full strength. Leave a small margin before the visibility boundary. |
| `history_mib` | 12 | Memory budget in MiB for cells outside the active area. Active cells use additional memory. |

For a dense custom level, check the free-memory overlay in its busiest area with A-Life running. Reducing the history budget frees memory at the cost of more reads when backtracking. Reducing the active radius also reduces the amount of visible geometry, so adjust fog and visibility together.

The [A-Life profile](runtime/gamedata/config/xbox360_alife.ltx) controls online/offline switching independently of XCell. The [sound profile](runtime/gamedata/config/xbox360_sound_cache.ltx) sets the decoded PCM cache size. The [rain profile](runtime/gamedata/config/xbox360_rain.ltx) controls streaks and dynamic collision range. Windows DLLs and mods that require R2 or newer renderers need separate porting work.

### Limit texture resolution per level

To reduce texture memory use without shortening the draw distance, create `gamedata/levels/<level_name>/xbox360_texture_caps.ltx` in the installed game folder. This is the [l07_military configuration](runtime/gamedata/levels/l07_military/xbox360_texture_caps.ltx) shipped with the port.

```ini
[max_dimension]
level_lods = 1024
level_lods_nm = 1024
```

Both textures store details for distant objects. Each DDS starts at 2048 × 2048. With a limit of 1024 pixels, the engine skips the largest mip level and loads the remaining 11 levels, starting at 1024 × 1024. This saves **8 MiB** of texture memory across the two files. The original DDS files stay unchanged.

For example, if your map has a `gamedata/levels/my_level/rock_atlas.dds` texture, add the following to `gamedata/levels/my_level/xbox360_texture_caps.ltx`.

```ini
[max_dimension]
rock_atlas = 512
```

Use the texture name without `.dds` and a power of two from 4 to 2048. The limit applies to the longer side, so a 2048 × 1024 texture with a complete mip chain loads at 512 × 256. The engine uses existing mip levels and cannot generate missing ones. These rules apply only to textures stored in that level's directory. Remove an entry to restore normal loading for that texture.

### World texture quality by level

Edit `gamedata/config/xbox360_texture_lod.ltx` and reload the level. Add a level folder name under `[levels]`, for example `my_level = 3`.

Use 4 for the Xbox baseline, 3 for intermediate quality or 2 for the highest allowed quality. Unlisted levels use 4.

The default configuration uses an 8 MiB upgrade budget and checks for 128 MiB of free memory during texture upgrades.


## Credits

- **GSC Game World** — original developers of *S.T.A.L.K.E.R.: Shadow of Chernobyl* and the X-Ray engine.
- **[OpenXRay/xray](https://github.com/OpenXRay/xray)** — upstream X-Ray 1.0 source repository used as the basis for this port.
- **OpenAI Codex** — assistance with engine porting, optimization, test automation and documentation. Mostly with GPT-6 / 6.1 / 6.2 / 6.3 Astra & Sol
- **larn503** — Xbox 360 port author and hardware playtesting through the campaign.
- **Xenia Canary developers** — Xbox 360 emulation used for development and regression testing.
- **Lua.org and PUC-Rio**, **Xiph.Org Foundation** and the other third-party library authors — scripting, audio, video and supporting libraries. See the notices in the respective source directories.

The original engine's [license](License.txt) permits non-commercial use subject to its terms. Retain the copyright notices and license text when redistributing source or binaries. Third-party components retain their own licenses.