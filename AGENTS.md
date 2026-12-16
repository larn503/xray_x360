# Working on X-Ray 1.0 for Xbox 360

Start with [README.md](README.md) for the project overview and build instructions. See [Control Scheme](Control%20Scheme.md) for the default gamepad layout and [Gamedata Changes](Gamedata%20Changes.md) for the Xbox script, UI and configuration changes. Read [License.txt](License.txt) and the [dependency notices](vendor/README.md) before redistribution. This source tree builds independently of the original porting workspace.

## Engine map

Paths in this section are relative to `port/xray-x360/`.

| Area | Start here |
| --- | --- |
| Xbox application entry, startup and shutdown | `xbox360/lua_runtime/player.cpp` |
| Files, archive readers, memory and shared types | `xrCore/` |
| Frame loop, camera, environment, input | `xr_3da/` |
| Actor, UI, level transitions, A-Life and Lua bindings | `xr_3da/xrGame/` |
| R1 static lighting and XCell | `xr_3da/xrRender_R1/`, especially `cell_geometry_profile_xbox.h`, `cell_geometry_build_xbox.h` and `cell_geometry_cache_xbox.h` |
| World texture quality and DDS loading | `xbox360/runtime/render/world_lod.h` and `xr_3da/xrRender_R1/r1_texture_dds_xbox.cpp` |
| Collision, physics, audio and effects | `xrCDB/`, `xrODE/`, `xrSound/`, `xrParticles/` |
| Xbox menu generation | `xbox360/prepare-menu-options.py` and `xbox360/menu_options.script` |
| Executable metadata | `xbox360/locator_runtime/title.xlast` and `xbox360/locator_runtime/xex.xml` |

Preserve the classic single-player campaign, save compatibility and the original PC data layout. The release target links the engine into one XEX. Keep platform-specific code behind `_XBOX` in shared files. Preserve the existing Windows branches, legacy encodings, line endings and file name casing. Use language features supported by the XDK compiler. Avoid unrelated formatting changes.

The menu label is `xenon_1.0`. Change it in the Xbox branch of `CMainMenu::GetGSVer()` in `xr_3da/xrGame/MainMenu.cpp` when cutting a new release. Keep it independent of the checkout hash. Leave the title ID, SPA section and save format unchanged for a label change.

## Build from the repository root

Use Windows, Python 3.11, Xbox 360 XDK 21256.3 and the [bundled sources](vendor/README.md). Set `XEDK` to the installed XDK root. Use a short local output path. Example in PowerShell

```powershell
python -B .\build_release.py --check
python -B .\build_release.py --out .\out --jobs 4
```

- Run each step only after the previous one succeeds. The check validates tool paths, title IDs, bundled dependency hashes and compilation inputs. Investigate file or line-ending differences before changing any reference hashes.
- The Visual Studio 2010 solution uses the same script. Select **Release | Xbox 360** with XDK integration. Keep machine-specific paths in the environment or an untracked `local.user.props`.
- `release/inputs.json` controls compilation flags, object groups, static libraries and link order. When adding a translation unit, update the manifest as well as the project and filters. Check existing groups for duplicate definitions. Preserve the order of the linker inputs.
- Add `--incremental` for iterative builds. Use a fresh build directory for release verification or after changing the toolchain. A build with `--only` skips linking. Check the first failing unit's log, then the relevant library log or `link.log`, `title.log` and `image.log` under `build/`.
- The game executable is `out/default.xex`. Keep the intermediate objects, libraries, `player.exe` and logs in `build/` on the PC. Use `--build-dir` and `--out` for separate, non-nested paths. Only a successful image build replaces `out/default.xex`. Never package the whole working directory.

## Game files and configuration

Prepare a separate, writable game directory. With `default.xex` and the player's 14 classic archives (`gamedata.db0` through `gamedata.dbd`) already in that directory, run

```powershell
python -B .\prepare_game.py "D:\SoC-Xenon"
```

The two-argument form accepts an archive directory or clean unpacked files as input and a separate output directory. It leaves the archives and executable in place. Check for both `PASS` and `Prepared`. Identical files are skipped. Review conflicts before using `--update`, which backs up and replaces changed port files. Back up saves separately before tests.

- `soc_archives.py` looks for the newest copy of each required file. Retain the bounds, CRC and edition checks. In the runtime, test both retail archive formats independently of the UI locale. Verify the same XEX with English and Russian archives through a new game. Keep fallback labels specific to Xbox options. Keep original archives read-only.
- Loose files override the archives. Edit the source settings in `runtime/gamedata/` or the appropriate generator. Edits to a generated installation are local to that installation. Check the scripts in `release/script-edits.json` and the UI and NPC generators when changing Lua or XML.
- `release/overlay.json` lists the 22 fixed SHA-256 checks. Keep ui_credits.xml mandatory and compare it with the player’s original XML in verify_overlay.py. Only the looping background layer may be removed. When an intentional change affects generated files, compare the affected bytes, review the diff and update only the expected hashes for those files. Verify a fresh installation and a second run. Keep the original file checks intact.
- Keep level-specific settings in the LTX profiles. A-Life switching distance is independent of XCell visibility and fog. Use `runtime/gamedata/levels/<level>/xbox360_texture_caps.ltx` to cap individual level textures. Only mip levels present in the source can be selected.
- [World texture LOD](runtime/gamedata/config/xbox360_texture_lod.ltx) sets the best allowed quality by level folder. With the shipped automatic settings, six underground levels allow LOD 2. Keep unmeasured maps at the default of 4. The 8 MiB budget covers estimated upgrades. The 128 MiB reserve is checked during upgrades and can be consumed later during play. When changing this policy, test a transition from an upgraded level to a baseline level and back. Check that the release count includes both initial and deferred upgrades.

## Preparing a release

- Build once and use the same `default.xex` for English and Russian. Prepare each language in a separate clean directory using its matching classic 1.0006 files. For example, run `python -B .\prepare_game.py "D:\SoC-EN" ".\out\EN"` and copy the freshly built XEX into that directory. Repeat with the Russian source and a different destination.
- For each language, include the matching generated `gamedata/` tree, `application_boot_fs.ltx`, `data/bootstrap.ltx`, the executable and applicable license notices. Preserve the empty runtime directories created by the script. Keep the 14 original PC archives out of the release. Players supply those alongside the XEX.
- Check the extracted package in a writable test directory with the matching archives. Verify the localized credits and the installed `gamedata/config/xbox360_texture_lod.ltx`. Rebuilding the executable alone leaves previously generated game files untouched.

## Porting and testing

- PC game files use little-endian fields. Xenon is big-endian. Convert fields once at the format boundary, check sizes, indices and offsets before allocation, and preserve byte streams such as text and compressed payloads. Validate against a known PC sample when changing a reader.
- Xbox audio uses XAudio2 and X3DAudio from the XDK. Keep EAX and OpenAL includes in Windows-only code. Preserve the 12 legacy sound environment fields and their ranges when changing the reader or mixer.
- CPU and GPU share 512 MB. Measure minimum free memory during loading, play, saving and repeated level transitions. Check resource release after unloading a level. Emulator memory and timings are useful for comparisons but do not establish console headroom.
- XCell keeps active cells around the player. `history_mib` limits inactive cells only. Keep `radius_visible_m` within `radius_m` and leave room for fog and fading. Compare a cold cache with a second visit. If the disk format changes, invalidate incompatible cache entries and test a rebuild in a scratch game folder.
- XCell v4 groups geometry ranges by shared cells. The first visit after upgrading from v3 rebuilds the cache in data/cells/. Allow space for the temporary copy. Do not ship generated caches.
- For a detailed startup log, place an empty detailed_log.flag next to default.xex before launch. Remove it and restart before measuring performance. Normal play batches routine lines and flushes important messages immediately. A hard shutdown may lose the last batch.
- Start with Xenia Canary in a separate test profile. Check the main menu and version, then exercise the changed feature. For gameplay changes include a new game, a save and reload, a level transition and a return to the menu. For performance comparisons keep the save, camera path, weather, frame cap and cache state consistent.
- Use physical Xbox 360 hardware for console-specific checks only with the owner's authorization. Keep automated tests separate from the player's saves and manual installation. Stop on unexpected console state or loss of connection. Never change system settings or storage outside the authorized game folder.
- Report the revision, build command, target, test conditions and relevant log or image evidence. Distinguish build success, emulator results and physical hardware results. State which checks were skipped.
- Keep generated game files, PC archives, saves, captures, local machine paths, credentials, Microsoft Xbox 360 XDK files and binaries out of source control. Package the executable separately from source. Retain the license and third-party notices.
