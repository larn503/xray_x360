"""Prepare Xbox 360 files directly from your own classic SoC archives."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
from soc_archives import ARCHIVES, find_archives, read_inputs
from verify_overlay import verify_overlay

ROOT = Path(__file__).resolve().parent
XBOX = ROOT / 'port/xray-x360/xbox360'
BINDERS = ('xr_motivator', 'game_stats', 'bind_physic_object')
EDITS = json.loads((ROOT / 'release/script-edits.json').read_text(encoding='utf-8'))


def digest(data):
    return hashlib.sha256(data).hexdigest()


def generate(src, folder):
    expected = json.loads((ROOT / 'release/overlay.json').read_text(encoding='utf-8'))
    runtime = ROOT / 'runtime'
    for name in ('application_boot_fs.ltx', 'data/bootstrap.ltx',
                 *('gamedata/' + rel for rel in expected if rel.endswith('.ltx'))):
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(runtime / name, folder / name)
    overlay = folder / 'gamedata'
    for name in ['captures', 'logs', 'data/cells', 'data/cform', 'data/saves', 'data/shaders_cache']:
        (folder / name).mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, '-B', XBOX / 'prepare-menu-options.py', src, overlay], check=True)
    for name in BINDERS:
        subprocess.run([sys.executable, '-B', XBOX / 'lua_runtime/npc_lifecycle/prepare.py',
                        src / 'scripts' / (name + '.script'), overlay], check=True)
    for rel, edit in EDITS.items():
        data = (src / rel).read_bytes()
        if digest(data) != edit['base']:
            raise ValueError(f'{rel} does not match the tested original. Check the game edition and patch archives.')
        lines = data.splitlines(keepends=True)
        for start, stop, addition in reversed(edit['changes']):
            lines[start:stop] = [addition.encode('cp1251')]
        (overlay / rel).write_bytes(b''.join(lines))
    verify_overlay(src, overlay, expected)


def unpack_selected(archives, folder):
    names = [f'config/ui/{name}.xml' for name in
             ('ui_credits', 'ui_mm_main', 'ui_mm_opt', 'ui_numpad_wnd')]
    names.extend(f'scripts/{name}.script' for name in (*BINDERS, 'ui_numpad'))
    names.extend(EDITS)
    selected = read_inputs(archives, names)
    for name in names:
        archive, data = selected[name]
        dest = folder / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
        print(f'{archive} -> {name}', flush=True)


def install(stage, out, update):
    if not out.exists():
        stage.rename(out)
        return

    # Inspect the entire destination before replacing any file. Leave unrelated
    # files (including saves, mods, game archives and the XEX) strictly alone.
    dirs, new, changed = [], [], []
    for path in sorted(stage.rglob('*')):
        rel = path.relative_to(stage)
        dest = out / rel
        if dest.is_symlink() or dest.resolve() != dest:
            raise ValueError(f'Linked output path: {dest}')
        if dest.exists() and dest.is_dir() != path.is_dir():
            raise ValueError(f'File/directory conflict: {dest}')
        if path.is_dir():
            dirs.append(dest)
        elif not dest.exists():
            new.append(rel)
        elif path.read_bytes() != dest.read_bytes():
            changed.append(rel)
    if changed and not update:
        raise ValueError('Existing files differ: ' + ', '.join(map(str, changed))
                         + '. Use --update to back up and replace these files.')
    if changed:
        backup = Path(tempfile.mkdtemp(prefix=out.name + '-backup-', dir=out.parent))
        print(f'Backup: {backup}', flush=True)
        for rel in changed:
            (backup / rel).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(out / rel, backup / rel)

    installed = []
    try:
        for directory in dirs:
            directory.mkdir(exist_ok=True)
        for rel in new + changed:
            (stage / rel).replace(out / rel)
            installed.append(rel)
    except OSError:
        for rel in reversed(installed):
            if rel in changed:
                shutil.copy2(backup / rel, out / rel)
            else:
                (out / rel).unlink()
        raise
    print(f'Added {len(new)}, updated {len(changed)} files.')


def prepare(args):
    src = args.source.resolve(strict=True)
    out = (args.output or src).resolve()
    archives = find_archives(src)
    if out.is_relative_to(ROOT) and not out.is_relative_to(ROOT / 'out'):
        raise ValueError('Use a separate game directory or the out/ build directory.')
    if out == src:
        if not archives or not (out / 'default.xex').is_file():
            raise ValueError('In-place setup requires default.xex and gamedata.db* in the Xbox folder.')
    elif out.is_relative_to(src) or src.is_relative_to(out):
        raise ValueError('Keep the game source and destination trees separate.')
    if out.exists() and not out.is_dir():
        raise ValueError(f'Not a directory: {out}')
    if not archives and not all((src / sub).is_dir() for sub in ('scripts', 'config')):
        raise ValueError('Expected gamedata.db0 ... gamedata.dbd or unpacked config/ and scripts/.')
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        stage = Path(tmp) / 'game'
        if archives:
            src = Path(tmp) / 'inputs'
            unpack_selected(archives, src)
        generate(src, stage)
        install(stage, out, args.update)
    print(f'Prepared: {out}')
    missing = [name for name in ('default.xex', *ARCHIVES) if not (out / name).is_file()]
    if missing:
        print('Still needed to play: ' + ', '.join(missing))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='Directory with original archives or unpacked config/ and scripts/')
    parser.add_argument('output', type=Path, nargs='?', help='Game folder. Omit when source already contains default.xex and archives.')
    parser.add_argument('--update', action='store_true', help='Back up and replace differing port files')
    args = parser.parse_args()
    try:
        prepare(args)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))


if __name__ == '__main__':
    main()
