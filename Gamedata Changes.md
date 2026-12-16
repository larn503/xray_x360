# Merging Xbox 360 gamedata changes

This guide covers **xenon_1.0** and the classic PC release of Shadow of Chernobyl 1.0006. All paths below are relative to `gamedata/` unless stated otherwise.

The engine reads loose files before the packed archives. **A loose script replaces the entire archived script.** If your mod and the Xbox port change the same file, merge them into one loose copy. Keep the original `gamedata.db*` archives intact.

## Start with a clean reference

1. Keep three copies of each conflicting file. Use the original PC file from the same patch and language as the common base, the clean Xbox file as one side and your mod as the other.
2. Start from the Xbox file for small mods. For a heavily rewritten script, find the functions listed below and port the changes by name. Keep the mod's extra conditions, callbacks and save fields.
3. Save the merged files under the same relative paths in a separate test installation. Preserve the script encoding and line endings. Back up saves before loading them with a mod.

If you already have the clean Xbox files, skip generation. Otherwise run this from the source repository root with Python 3.11. Use a fresh output folder outside the source and PC game directories.

```powershell
python -B .\prepare_game.py "D:\SoC-PC" "D:\SoC-Xbox-Reference"
```

The first folder contains the original archives. The second receives the loose files. A message about missing archives and `default.xex` in the reference folder is expected. The two-folder command does not copy them. Keep this reference separate from your mod. Running `--update` on a modded installation can replace your edits.

### See the exact Lua changes without unpacking the game

Run this in PowerShell from the repository root. Adjust the two paths on the last line. The example prints the differences for `task_manager.script`. Change `name` to inspect another patched script. The reader picks the newest archived copy, so files from later PC patches take precedence.

```powershell
@'
import difflib, sys
from pathlib import Path
from soc_archives import find_archives, read_inputs

pc, reference = map(Path, sys.argv[1:])
name = "scripts/task_manager.script"
archive, original = read_inputs(find_archives(pc), [name])[name]
patched = (reference / "gamedata" / name).read_bytes()
def lines(data):
    return data.decode("cp1251", errors="replace").splitlines()
sys.stdout.reconfigure(errors="replace")
for line in difflib.unified_diff(lines(original), lines(patched),
                                 archive + "/" + name, "Xbox/" + name, lineterm=""):
    print(line)
'@ | python -B - "D:\SoC-PC" "D:\SoC-Xbox-Reference"
```

This comparison displays classic scripts as Windows-1251. Use the original bytes in your editor if a mod uses a different encoding. For the options dialog, use the [complete Xbox Lua source](port/xray-x360/xbox360/menu_options.script) directly.

## Gameplay scripts

The port patches eight existing scripts and supplies one replacement options dialog. [script-edits.json](release/script-edits.json) contains the exact inserted Lua for the four files below. Each edit is `[start, stop, replacement]` using zero-based lines in the **unmodified** file, with `stop` excluded. Equal indices mean insertion. The [installer](prepare_game.py) verifies the original hash and applies the edits from bottom to top. Line numbers will shift in a mod.

### `scripts/task_manager.script` — load tasks with no target

In `CRandomTask:load(p)`, a missing target can arrive as either signed `-1` or unsigned `4294967295` (the same 32 bits). Replace the old target test immediately after the existing `p:r_u32()` read.

```lua
local has_target = selected_target ~= -1 and selected_target ~= 4294967295
if has_target then
    self.task_info[id].selected_target = selected_target
else
    self.task_info[id].selected_target = nil
end
```

Keep the following `last_task_time` read **unconditional**. Change the condition around the existing defense target lookup to

```lua
if has_target and self.task_info[id].type == "defend_lager" then
```

Keep the existing body and closing `end`. Do not add a second read, return early or change the save writer. Skipping the time field would shift the rest of the save packet.

### `scripts/_g.script` — story information lookup

Declare `local cordon_story_info` immediately above `has_alife_info(info_id)`. Insert this block at the start of the function, before the original A-Life lookup.

```lua
if not cordon_story_info then
    cordon_story_info = rawget(_G, "xr_cordon_story_info")
end
if cordon_story_info then
    local found = cordon_story_info(info_id)
    if found ~= nil then
        return found
    end
end
```

Both `true` and `false` are final answers. If the hook is missing or returns `nil`, run the existing lookup, including the missing-simulator check. If your mod overrides story flags, evaluate its overrides before this block.

### `scripts/se_respawn.script` — spread offline spawn attempts across updates

Merge **all six edits together** from the [respawn entry](release/script-edits.json). The engine can pause an eligible respawner between attempts. Lua must then resume at the next attempt without repeating the earlier ones.

| Location | What to keep |
| --- | --- |
| After `se_respawn:create`, before `se_respawn:spawn` | Insert the original function reference, weak-key `pending_minimum` table and the three helpers `pause_between_attempts`, `fill_minimum` and `try_regular`. |
| `spawn()` | Keep the cleanup of missing or dead objects and the probability checks. Replace the minimum loop with `fill_minimum(self)` and return. Replace the ordinary loop with `try_regular(self, 1, self.max_spawn)`. |
| Start of `update()` | Check `xr_cordon_respawn_resuming(self.id)` when available. Resume the minimum fill for a stored `true`, or resume the regular loop with its saved `next_attempt` and `limit`. Return after resuming. Clear stale state before a fresh update. |
| Start of `update_online()` | Clear `pending_minimum[self]` before any early return. |
| End of file | Keep the guarded call to `xr_cordon_respawn_overlay_loaded()`. |

Keep the guards on `xr_cordon_respawn_yield`. The shipped code only requests a pause for non-item spawners with no parent and the original `create` method. Preserve the mod's population limits and condition lists in the helpers if it changes the loops. A pending attempt belongs to the current Lua object and adds no save fields.

### `scripts/smart_terrain.script` — avoid repeated graph and condition lookups

- Place the local `level_name_cache` and `level_name_for_vertex(vertex)` helper above `se_smart_terrain:smart_terrain_accepts_obj`. Key the table by **game graph vertex ID**. Use it for `obj.m_game_vertex_id` there and for `self.m_game_vertex_id` in `get_level_name()`.
- In `enabled(obj)`, retain the disabled check. Call `register_if_needed()` only when `self.registred ~= true` and `initialize_if_needed()` only when `not self.initialized`. The spelling `registred` matches the original field.
- Inside the availability and population checks, start with `local b = agreed`. Call `self:obj_accepts_smart_terrain(obj)` only if `obj.smart_terrain_conditions` exists. Still call `self:smart_terrain_accepts_obj(obj, b)`.

If a mod adds unconditional checks to any skipped method, preserve those checks. Cache only the level name for a vertex. Eligibility can change during play.

## Object cleanup and statistics

The [lifecycle generator](port/xray-x360/xbox360/lua_runtime/npc_lifecycle/prepare.py) patches three scripts. The two cleanup helpers have the same local name but different bodies. Copy each linked helper into its own script immediately **above** the corresponding `net_destroy()` function.

| Script and function | Exact insertion point for `release_online_state(st, self.object)` |
| --- | --- |
| `scripts/xr_motivator.script` · `motivator_binder:net_destroy()` | Use [release.lua](port/xray-x360/xbox360/lua_runtime/npc_lifecycle/release.lua). Call it after the active scheme's final event and immediately before `db.del_obj(self.object)`. |
| `scripts/bind_physic_object.script` · `generic_physics_binder:net_destroy()` | Use [release_physics.lua](port/xray-x360/xbox360/lua_runtime/npc_lifecycle/release_physics.lua). Call it after the final event and the existing particle stop, immediately before `db.del_sl(self.object)`. |

The NPC helper clears the planner, owned animation and movement callbacks, and references held by specific schemes. The physics helper releases the object's scheme actions, including `ph_on_hit` and `ph_death`. Keep the ownership checks and the original deletion of `db.storage` entries. Run any mod callbacks that need live scheme state before cleanup. Never clear another object's shared state.

In **`scripts/game_stats.script`**, place this helper after the local `stats` declaration and before `initialize()`.

```lua
local function record_recent_stat(entry)
    if table.getn(stats) >= 64 then table.remove(stats, 1) end
    table.insert(stats, entry)
end
```

Replace the eight original `table.insert (stats, t)` calls with `record_recent_stat(t)`. Leave the helper's own insert and the shutdown reader intact. The limit covers recent statistics only. If your mod uses this table as a permanent event history, keep that history separately.

## Menu, keypad and localization

Use the [UI generator](port/xray-x360/xbox360/prepare-menu-options.py) as the reference for widget names and placement. XML generation also changes indentation. Compare elements and attributes when merging a custom UI.

| File | Xbox changes to preserve |
| --- | --- |
| `config/ui/ui_mm_main.xml` | Remove the `btn_quit` and `btn_multiplayer` buttons from each menu page. The `static_version` area uses x 55, y 699, width 310 and height 28 in the original layout. |
| `config/ui/ui_mm_opt.xml` | Keep the four Xbox tabs, per-tab Defaults buttons and `tab_bindings` with seven rows per page. Preserve each widget's `window_name`, option entry and group. |
| `scripts/ui_mm_opt_main.script` | This is a complete replacement from [menu_options.script](port/xray-x360/xbox360/menu_options.script). Merge custom tabs into the Xbox dialog. Keep the action order, `pad_binding_edit` capture flow, apply/discard logic and `xbox_save_options` on acceptance. |
| `scripts/ui_numpad.script` | Add `self:SetWindowName("xbox_code_panel")` at the start of `numpad:InitControls()` so the controller can identify the keypad. |
| `config/ui/ui_numpad_wnd.xml` | For each `btn_*` missing `texture_h`, copy the value of `texture_t` into a new `texture_h` element for the focused button. Preserve existing hover textures. |
| `config/ui/ui_credits.xml` | Under `global_wnd`, remove only the `auto_static` layer whose `texture` is `ui\ui_mm_credits_back`. This removes the looping background video. Keep the static artwork, animation, text and credit order from the player's edition. |
| `config/text/eng/st_xbox360_options.xml` and `config/text/rus/st_xbox360_options.xml` | Keep both Xbox string tables. For a translation, copy one to `config/text/<language>/st_xbox360_options.xml`, keep the `ui_xbox_*` IDs and translate the text. The engine falls back to English if the entire language file is absent. |

**Options XML and Lua work as a pair.** Video keeps gamma, contrast and brightness and adds camera FOV (1.5° steps), FXAA, FPS/free memory and the frame cap. Sound keeps game and music volume. Gameplay keeps difficulty, tips and HUD options. Controls uses separate X/Y sensitivity, Y inversion, acceleration, aim assist and [controller bindings](Control%20Scheme.md). When adding an option, update the XML, its Lua widget list, the tab defaults and the translated labels together.

## Xbox configuration files

These eight files come from [runtime/gamedata](runtime/gamedata/). Copy them as loose files. A mod that changes the same profile should merge individual sections and keys. These settings are independent of the original PC archives.

| Profile | Purpose and shipped settings |
| --- | --- |
| [config/xbox360_cells.ltx](runtime/gamedata/config/xbox360_cells.ltx) | XCell streaming, radial fog and fading. Unlisted levels use full geometry. Enabled levels inherit 24 m cells, 148 m loading and visibility radii, 140 m fog end and 12 MiB of inactive cell history unless overridden. Keep `radius_visible_m` within `radius_m`. Active cells use additional memory. |
| [config/xbox360_texture_lod.ltx](runtime/gamedata/config/xbox360_texture_lod.ltx) | Sets the best allowed world texture LOD by level folder. Six underground maps allow 2. Other maps default to 4. The estimated upgrade budget is 8 MiB with a 128 MiB reserve when promoting textures. Reload the level to apply edits. |
| [config/xbox360_alife.ltx](runtime/gamedata/config/xbox360_alife.ltx) | Sets A-Life switching to 80 m on `l07_military` and `l11_pripyat`. Other maps inherit the simulator setting. The model pool releases unused models on unload. Changing XCell distance does not change A-Life distance. |
| [config/xbox360_rain.ltx](runtime/gamedata/config/xbox360_rain.ltx) | Limits rain to 650 streaks, sets dynamic collision checks to a 450 cm radius and scales streak width to 124%. A radius of zero restores the full dynamic collision area. |
| [config/xbox360_sound_cache.ltx](runtime/gamedata/config/xbox360_sound_cache.ltx) | Gives decoded PCM audio a 12 MiB cache and protects reused sounds. |
| [config/xbox360_ui_residency.ltx](runtime/gamedata/config/xbox360_ui_residency.ltx) | Keeps selected UI textures and maps resident. A positive value caps the texture dimension in pixels. Zero keeps the texture resident without a profile cap. Review the names if a mod replaces the UI atlases. |
| [config/xbox360_weather_residency.ltx](runtime/gamedata/config/xbox360_weather_residency.ltx) | Allows 4096 KiB each for weather effects and textures retained for the return to normal weather. The warm-up check uses a 16384 KiB free-memory floor. |
| [levels/l07_military/xbox360_texture_caps.ltx](runtime/gamedata/levels/l07_military/xbox360_texture_caps.ltx) | Caps `level_lods` and `level_lods_nm` at 1024 pixels on Army Warehouses. For custom maps use the same filename under the level directory and texture names without `.dds`. The loader needs existing mip levels. |

## Check the merge

- **Clean reference.** [overlay.json](release/overlay.json) lists 22 fixed file hashes. [verify_overlay.py](verify_overlay.py) checks the 23rd file, localized credits, against the original XML. A modded file is expected to differ. Keep the reference hashes intact.
- **Gameplay.** Start a new game, accept a task, save and reload. Test a save with no selected task target as well. Leave an area with NPCs and physics objects, return, then change levels and reload. Check for duplicate spawns, missing interactions and Lua errors.
- **UI.** Test Apply and Cancel, reopen settings, reassign a button and check keypad focus. Check both the language of the Xbox labels and the credits.
- **Memory.** Enable the FPS and free-memory display. Revisit the same populated area several times, opening the PDA and inventory on each pass. Compare against a clean installation using the same save and route.
