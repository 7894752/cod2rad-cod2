#!/usr/bin/env python3
"""Build cod2rad with pinned VC7.1 using only Python's standard library. Never run outputs."""
from __future__ import annotations
import argparse
import contextlib
import datetime
import json
import os
from pathlib import Path, PureWindowsPath
import shlex
import shutil
import subprocess
import sys
import uuid

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
from build_support import sha, input_path, record, verify_files, run, normalized_target, owned_link, HIDDEN
from stamp_meta import apply_policy, metadata_offsets


def output_path(path):
    path = path.resolve()
    if path == HERE or not path.is_relative_to(HERE):
        raise ValueError('Output directories must be inside ' + str(HERE))
    return path


@contextlib.contextmanager
def project_tree(stage, wine_prefix=None):
    """Use E:/projects/cod2src, refusing foreign paths and preserving existing project links."""
    logical_tree = 'E:\\projects\\cod2src'
    if wine_prefix is not None:
        devices = wine_prefix / 'dosdevices'
        if not devices.is_dir():
            raise ValueError('Use an existing Wine prefix')
        mapping = devices / 'e:'
        if not os.path.lexists(mapping):
            with owned_link(mapping, stage, wine=True):
                yield stage / 'projects/cod2src', logical_tree, False
            return
        drive = mapping.resolve()
    else:
        import ctypes
        mask = ctypes.windll.kernel32.GetLogicalDrives()
        if not mask & (1 << 4):
            subprocess.run(['subst.exe', 'E:', str(stage)], check=True, capture_output=True, creationflags=HIDDEN)
            try:
                yield Path(logical_tree), logical_tree, False
            finally:
                result = subprocess.run(['subst.exe'], check=True, capture_output=True, text=True, creationflags=HIDDEN)
                target = next((line.split('=>', 1)[1].strip() for line in result.stdout.splitlines()
                               if line.upper().startswith('E:\\') and '=>' in line), None)
                if target is None or normalized_target(target) != normalized_target(stage):
                    raise RuntimeError('E: mapping changed; leaving it untouched')
                subprocess.run(['subst.exe', 'E:', '/D'], check=True, capture_output=True, creationflags=HIDDEN)
            return
        drive = Path('E:/')
    tree = drive / 'projects/cod2src'
    if os.path.lexists(tree):
        try:
            target = os.readlink(tree)
        except OSError as error:
            raise RuntimeError('Refusing existing source path that is not our project junction: ' + str(tree)) from error
        if tree.resolve() != (ROOT / 'src').resolve():
            raise RuntimeError('Refusing foreign source junction: ' + str(tree))
        try:
            yield tree, logical_tree, True
        finally:
            if os.readlink(tree) != target or tree.resolve() != (ROOT / 'src').resolve():
                raise RuntimeError('Project junction changed; it was left untouched')
        return
    parent = drive / 'projects'
    if parent.is_dir():
        with owned_link(tree, stage / 'projects/cod2src', wine=wine_prefix is not None):
            yield tree, logical_tree, False
    else:
        with owned_link(parent, stage / 'projects', wine=wine_prefix is not None):
            yield tree, logical_tree, False


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--vc7', type=Path, required=True, help='Visual C++ 7.1 (13.10.3077) Vc7 folder; files are SHA-256 pinned')
    ap.add_argument('--sdk', type=Path, help='Defaults to VC7/PlatformSDK; headers are SHA-256 pinned')
    ap.add_argument('--link-sdk', type=Path, required=True, help='Folder with lib/user32.lib, gdi32.lib, winmm.lib (see build/README.md)')
    ap.add_argument('--out', type=Path, default=HERE / 'out/cod2rad')
    ap.add_argument('--strict-sources', action='store_true')
    ap.add_argument('--identical', action='store_true', help='Restore only timestamps/PDB GUID and age; require original SHA-256')
    ap.add_argument('--wine', nargs='?', const='wine')
    ap.add_argument('--wine-prefix', type=Path)
    args = ap.parse_args()
    manifest_path = HERE / 'sources/cod2rad.json'
    m = json.loads(manifest_path.read_bytes())
    if m['toolchain']['files'].get('bin/cl.exe') != '2ecf86a3edfd3deae498e08298e210e984537ce9e11759930561e43f40bd2515':
        raise ValueError('Manifest must pin VC7.1 13.10.3077')
    vc7 = args.vc7.resolve()
    sdk = (args.sdk or vc7 / 'PlatformSDK').resolve()
    roots = dict(vc7=vc7, sdk=sdk, link_sdk=args.link_sdk.resolve())
    verify_files(vc7, m['toolchain']['files'])
    verify_files(sdk, m['sdk_files'])
    for name, files in m['library_files'].items():
        verify_files(roots[name], files)
    sources = {u['source']:u['source_sha256'] for u in m['translation_units']}
    sources.update(m['source_headers'])
    actual = {name:sha(ROOT / name) for name in sources}
    if args.strict_sources and actual != sources:
        raise ValueError('Sources differ from the qualified manifest: ' + ', '.join(n for n in sources if actual[n] != sources[n]))
    out = output_path(args.out); out.mkdir(parents=True, exist_ok=True)
    objects = out / 'obj'; objects.mkdir(exist_ok=True)
    work = out / ('run_' + datetime.datetime.now().strftime('%Y%m%d_%H%M%S') + '_' + uuid.uuid4().hex[:8])
    work.mkdir()
    stage = work / 'stage'
    shutil.copytree(ROOT / 'src', stage / 'projects/cod2src')
    verify_files(stage, {'projects/cod2src/' + n.removeprefix('src/'):h for n,h in actual.items()})
    env = os.environ.copy()
    for name in ('CL', '_CL_', 'LINK', '_LINK_', 'INCLUDE', 'LIB', 'LIBPATH'):
        env.pop(name, None)
    env['PATH'] = os.pathsep.join([str(vc7 / 'bin'), str(vc7.parent / 'Common7/IDE'), env.get('PATH', '')])
    wine = shlex.split(args.wine or 'wine') if args.wine or os.name != 'nt' else []
    prefix = (args.wine_prefix or Path(env.get('WINEPREFIX', str(Path.home() / '.wine')))).resolve() if wine else None
    if wine:
        env['WINEPREFIX'] = str(prefix)
    def win(path):
        if not wine:
            return str(path)
        result = subprocess.run([*wine[:-1], 'winepath', '-w', str(path)], env=env, capture_output=True, text=True)
        if result.returncode:
            raise RuntimeError('winepath failed for ' + str(path))
        return result.stdout.strip()
    def tool(name):
        return [*wine, win(input_path(vc7, 'bin/' + name))]
    receipt = dict(cold=True, manifest_sha256=sha(manifest_path), source_hashes=actual,
                   started=datetime.datetime.now().astimezone().isoformat(), compiles=[])
    with project_tree(stage, prefix) as (tree, logical_tree, reused):
        receipt.update(reused_project_junction=reused, source_tree=logical_tree)
        for index, unit in enumerate(m['translation_units'], 1):
            rel = Path(unit['source']).relative_to('src')
            private = work / unit['obj']; private.mkdir()
            flags = m['compile_flag_sets'][unit['flags']]
            values = {name:win(path) for name,path in roots.items()}
            values.update(tree=logical_tree, tu_dir=str(PureWindowsPath(rel.parent)))
            command = [*tool('cl.exe'), *flags,
                       *['/I' + value.format(**values).replace('/', '\\') for value in m['include_order']],
                       '/Fo' + win(objects / unit['obj']), '/Fd' + win(private / 'compiler.pdb')]
            compile_env = env.copy()
            if '/YX' in flags:
                command.append('/Fp' + win(private / 'auto.pch'))
            else:
                compile_env['TMP'] = compile_env['TEMP'] = win(private)
            command.append(unit['compile_path'])
            print('[%d/%d] %s' % (index, len(m['translation_units']), unit['source']), flush=True)
            receipt['compiles'].append(run(command, tree / rel.parent, compile_env, private / 'compile.log'))
            pch = private / 'auto.pch'
            if pch.exists():
                pch.unlink()
        if reused:
            verify_files(ROOT, actual)
    values = {name:win(path) for name,path in roots.items()}
    response = list(m['link_flags'])
    response += ['/PDB:' + win(out / 'cod2rad.pdb'), '/OUT:' + win(out / 'cod2rad.exe'), '/MAP:' + win(out / 'cod2rad.map')]
    response += ['/LIBPATH:' + pattern.format(**values) for pattern in m['library_dirs']]
    response += [win(objects / u['obj']) for u in m['translation_units']]
    response += m['libraries']
    rsp = out / 'link.rsp'
    rsp.write_text('\n'.join('"' + value + '"' if ' ' in value else value for value in response) + '\n', encoding='ascii')
    print('Linking %d objects' % len(m['translation_units']), flush=True)
    receipt['link'] = run([*tool('link.exe'), '@' + win(rsp)], out, env, out / 'link.log')
    raw = out / 'cod2rad.exe'
    receipt.update(raw_sha256=sha(raw), object_hashes={u['obj']:sha(objects / u['obj']) for u in m['translation_units']})
    if args.identical:
        before = raw.read_bytes(); after = apply_policy(before, m['metadata'])
        changes = {i for i,(a,b) in enumerate(zip(before, after)) if a != b}
        if len(before) != len(after) or not changes <= metadata_offsets(before):
            raise RuntimeError('Metadata restoration changed an unauthorized byte')
        image = out / 'cod2rad_identical.exe'; image.write_bytes(after)
        digest = sha(image)
        receipt.update(identical_sha256=digest, expected_sha256=m['original_sha256'],
                       metadata_bytes_changed=len(changes), identical=digest == m['original_sha256'])
        print('SHA-256 ' + digest, flush=True)
    receipt['finished'] = datetime.datetime.now().astimezone().isoformat()
    record(out / 'build_receipt.json', receipt)
    print('Receipt: ' + str(out / 'build_receipt.json'), flush=True)
    if args.identical and not receipt['identical']:
        raise RuntimeError('Image differs from the original; no code or data was patched')
    if args.identical:
        print('IDENTICAL (literal SHA-256)', flush=True)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        print('ERROR: ' + str(error), file=sys.stderr, flush=True)
        sys.exit(1)
