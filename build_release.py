"""X-Ray Xenon Release build. Run on Windows with a local XDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import xml.etree.ElementTree as ET
import re
from threading import Lock
from functools import lru_cache
from concurrent.futures import ThreadPoolExecutor

ROOT = Path(__file__).resolve().parent


def read(name):
    return json.loads((ROOT / 'release' / name).read_text(encoding='utf-8'))


def run(cmd, label, directory):
    with (directory / (label + '.log')).open('wb') as log:
        proc = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, cwd=directory)
    if proc.returncode:
        raise RuntimeError(f'{label} failed ({proc.returncode}). See {directory / (label + ".log")}')


TITLE_DIR = ROOT / 'port/xray-x360/xbox360/locator_runtime'


def check_title():
    config = ET.parse(TITLE_DIR / 'xex.xml')
    game = ET.parse(TITLE_DIR / 'title.xlast').find('{http://www.xboxlive.com/xlast}GameConfigProject')
    title_id = int(config.find('titleid').attrib['id'], 0)
    section = config.find("section[@file='title.spa']")
    if (game is None or section is None or int(game.attrib['titleId'], 0) != title_id
            or section.attrib['name'] != f'{title_id:08X}'):
        raise ValueError('Title ID mismatch between title.xlast and xex.xml.')


def build_image(tools, exe, dest, output):
    # Keep ImageXex beside title.spa. Publish only a complete image, even
    # when the game folder is on a different drive.
    run([tools / 'spac.exe', '-noh', '-forceoverwrite', '-o', 'title.spa',
         TITLE_DIR / 'title.xlast'], 'title', dest)
    image = dest / 'player.xex'
    run([tools / 'imagexex.exe', '/out:' + str(image),
         '/config:' + str(TITLE_DIR / 'xex.xml'), exe], 'image', dest)
    with image.open('rb') as stream:
        if stream.read(4) != b'XEX2':
            raise ValueError(f'Invalid XEX image: {image}')
    output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output) as temp:
        staged = Path(temp) / 'default.xex'
        shutil.copyfile(image, staged)
        staged.replace(output / 'default.xex')
    image.unlink()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--xdk', type=Path, default=os.environ.get('XEDK'))
    parser.add_argument('--out', type=Path, default=ROOT / 'out', help='Game folder for default.xex')
    parser.add_argument('--build-dir', type=Path, default=ROOT / 'build', help='Intermediate files and logs')
    parser.add_argument('--jobs', type=int, default=2, choices=range(1, 17))
    parser.add_argument('--incremental', action='store_true', help='Reuse outputs with unchanged input timestamps and arguments')
    parser.add_argument('--check', action='store_true', help='Verify tool and input files only')
    parser.add_argument('--only', nargs='+', help='Compile selected groups without linking')
    args = parser.parse_args()
    if not args.xdk:
        parser.error('Set XEDK or pass --xdk.')
    xdk = args.xdk.resolve(strict=True)
    dest = args.build_dir.resolve()
    output = args.out.resolve()
    if dest.is_relative_to(output) or output.is_relative_to(dest):
        parser.error('Use separate, non-nested directories for --build-dir and --out.')
    tools = xdk / 'bin/win32'
    recipe = read('inputs.json')
    groups = recipe['groups']

    def path(name):
        rel = Path(name)
        if rel.is_absolute() or '..' in rel.parts:
            raise ValueError(f'Unexpected path in recipe: {name}')
        if rel.parts[0] == '@XDK':
            return xdk.joinpath(*rel.parts[1:])
        return ROOT / rel

    check_title()
    for exe in ['cl.exe', 'lib.exe', 'link.exe', 'spac.exe', 'imagexex.exe']:
        (tools / exe).resolve(strict=True)
    bundled = read('prerequisites.json')
    for name, expected in bundled.items():
        if hashlib.sha256(path(name).read_bytes()).hexdigest() != expected:
            raise ValueError(f'Bundled source differs: {name}')
    for units in groups.values():
        for name, key in units:
            path(name).resolve(strict=True)
            if key not in recipe['flags']:
                raise ValueError(f'No compiler options for {name}')
    print(f"Checked {len(bundled)} bundled files, {len(groups)} groups, {sum(map(len, groups.values()))} translation units.")
    if args.check:
        return
    selected = args.only or list(groups)
    if any(key not in groups for key in selected) or len(set(selected)) != len(selected):
        parser.error('Use unique group keys from release/inputs.json.')
    dest.mkdir(parents=True, exist_ok=True)

    def flags(key):
        yield '-showIncludes'
        for arg in recipe['flags'][key]:
            if arg.startswith('-FI'):
                yield '-FI' + str(path(arg[3:]).resolve(strict=True))
            elif arg.startswith('-I'):
                folder = path(arg[2:])
                if folder.is_dir():
                    yield '-I' + str(folder)
            else:
                yield arg

    lock = Lock()
    failed = []
    completed = []
    tasks = [(g, name, key) for g in selected for name, key in groups[g]]
    stamp = time.monotonic()

    @lru_cache(maxsize=None)
    def modified(name):
        try:
            return Path(name).stat().st_mtime_ns
        except FileNotFoundError:
            return None

    def compile_file(task):
        group, name, key = task
        folder = dest / group
        folder.mkdir(exist_ok=True)
        src = path(name)
        obj = folder / (src.stem + '.obj')
        cmd = [tools / 'cl.exe', *flags(key), '-Fo' + str(obj),
               '-Fd' + str(obj.with_suffix('.pdb')), src]
        state = obj.with_suffix('.json')
        signature = list(map(str, cmd))
        try:
            if args.incremental and obj.exists() and state.exists():
                entry = json.loads(state.read_text())
                if (entry['cmd'] == signature and
                        all(modified(k) == v
                            for k, v in entry['inputs'].items())):
                    return obj, False
            if state.exists():
                state.unlink()
            run(cmd, src.stem, folder)
            log = obj.with_suffix('.log').read_bytes().decode('mbcs', errors='replace')
            includes = {Path(s.split('including file:', 1)[1].strip()) for s in log.splitlines()
                        if 'including file:' in s}
            includes.add(src)
            inputs = {str(f): modified(str(f)) for f in includes}
            if None not in inputs.values() and (len(inputs) > 1 or b'#include' not in src.read_bytes()):
                entry = dict(cmd=signature, inputs=inputs)
                state.write_text(json.dumps(entry))
            return obj, True
        except RuntimeError as err:
            with lock:
                print(err, flush=True)
                failed.append(name)
            return obj, True
        finally:
            with lock:
                completed.append(name)
                if len(completed) % 25 == 0:
                    print(f'{len(completed)}/{len(tasks)} compiled or current, {len(failed)} failed, '
                          f'{time.monotonic()-stamp:.1f} s', flush=True)

    def archive(group):
        folder = dest / group
        objects = [folder / (Path(name).stem + '.obj') for name, _ in groups[group]]
        if group.startswith('o'):
            assert len(objects) == 1
            return objects[0]
        lib = folder / (group + '.lib')
        state = folder / 'archive.inputs'
        signature = json.dumps([(o.name, o.stat().st_mtime_ns) for o in objects])
        if args.incremental and lib.exists() and state.exists() and state.read_text() == signature:
            return lib
        state.unlink(missing_ok=True)
        run([tools / 'lib.exe', '/NOLOGO', '/OUT:' + str(lib), *objects], 'library', folder)
        state.write_text(signature)
        return lib

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        results = list(pool.map(compile_file, tasks))
        print(f'{sum(changed for _, changed in results)} compiled, {len(failed)} failed', flush=True)
        if failed:
            raise SystemExit(1)
        products = dict(zip(selected, pool.map(archive, selected)))
    print('Compiled', len(products), 'groups.')
    if args.only:
        return
    exe = dest / 'player.exe'
    lines = [f'/OUT:"{exe}"', f'/PDB:"{dest / "player.pdb"}"', f'/MAP:"{dest / "player.map"}"',
             f'/IMPLIB:"{dest / "player.lib"}"', f'/LIBPATH:"{xdk / "lib/xbox"}"']
    for entry in recipe['order']:
        lines.append(f'"{products[entry]}"' if entry in products else entry)
    rsp = dest / 'release.rsp'
    rsp.write_text('\n'.join(lines) + '\n', encoding='utf-16')
    run([tools / 'link.exe', '@' + str(rsp)], 'link', dest)
    build_image(tools, exe, dest, output)
    print(output / 'default.xex')


if __name__ == '__main__':
    main()
