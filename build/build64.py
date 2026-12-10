#!/usr/bin/env python3
"""Build cod2rad64 with pinned Visual Studio 2005 Beta 2 AMD64 tools, standard library only. Never run outputs."""
from __future__ import annotations
import argparse
import datetime
import json
import os
from pathlib import Path, PureWindowsPath
import shutil
import sys
import uuid

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
from build_support import sha, record, verify_files, run, project_tree, apply_patch
from stamp_meta import apply_policy, metadata_offsets
import link64


def output_path(path):
    path = path.resolve()
    if path == HERE or not path.is_relative_to(HERE):
        raise ValueError('Output directories must be inside ' + str(HERE))
    return path


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--vs8', type=Path, required=True,
                    help='Folder holding the VC and Common7 folders of Visual Studio 2005 Beta 2 (see build/README.md); files are SHA-256 pinned')
    ap.add_argument('--out', type=Path, default=HERE / 'out/cod2rad64')
    ap.add_argument('--strict-sources', action='store_true')
    ap.add_argument('--identical', action='store_true', help='Restore only timestamps, PDB GUID and age and the checksum; require original SHA-256')
    args = ap.parse_args()
    if os.name != 'nt':
        raise ValueError('The 64-bit build needs Windows (it starts the linker through the Windows API)')
    manifest_path = HERE / 'sources/cod2rad64.json'
    m = json.loads(manifest_path.read_bytes())
    vs8 = args.vs8.resolve()
    verify_files(vs8, m['toolchain_files'])
    actual = {name: sha(ROOT / name) for name in m['source_files']}
    if args.strict_sources and actual != m['source_files']:
        raise ValueError('Sources differ from the qualified manifest: ' + ', '.join(n for n in actual if actual[n] != m['source_files'][n]))
    revision = m['revision_patch']
    patch_hash = sha(ROOT / revision['file'])
    if args.strict_sources and patch_hash != revision['sha256']:
        raise ValueError('The revision patch differs from the qualified manifest: ' + revision['file'])

    out = output_path(args.out); out.mkdir(parents=True, exist_ok=True)
    objects = out / 'obj'; objects.mkdir(exist_ok=True)
    work = out / ('run_' + datetime.datetime.now().strftime('%Y%m%d_%H%M%S') + '_' + uuid.uuid4().hex[:8])
    work.mkdir()
    stage = work / 'stage'
    shutil.copytree(ROOT / 'src', stage / 'projects/cod2src')
    verify_files(stage, {'projects/cod2src/' + n.removeprefix('src/'): h for n, h in actual.items()})
    # cod2rad64.exe was built from a slightly different revision of the code: patch the staged copy, never src/
    patched_files = apply_patch(stage / 'projects/cod2src', (ROOT / revision['file']).read_bytes(), 'src/')
    print('Applied %s to %d staged files' % (revision['file'], len(patched_files)), flush=True)

    compiler = vs8 / 'VC/bin/amd64/cl.exe'
    base_env = {'SystemRoot': os.environ.get('SystemRoot', 'C:\\Windows'), 'PATH': ''}
    receipt = dict(manifest_sha256=sha(manifest_path), source_hashes=actual, revision_patch_sha256=patch_hash, patched_files=patched_files,
                   started=datetime.datetime.now().astimezone().isoformat(), compiles=[])
    with project_tree(stage, ROOT / 'src', reuse=False) as (tree, logical_tree, reused):
        receipt.update(source_tree=logical_tree)
        for index, unit in enumerate(m['translation_units'], 1):
            rel = Path(unit['source']).relative_to('src')
            private = work / unit['obj']; private.mkdir()
            values = dict(vs8=str(vs8), tree=logical_tree, tu_dir=str(PureWindowsPath(rel.parent)))
            includes = [value.format(**values).replace('/', '\\') for value in m['include_order']]
            command = [str(compiler), *m['compile_flag_sets'][unit['flags']], *['/I' + i for i in includes],
                       '/Fo' + str(objects / unit['obj']), '/Fd' + str(private / 'compiler.pdb'), unit['compile_path']]
            env = dict(base_env, PATH=str(compiler.parent) + ';' + str(vs8 / 'Common7/IDE'), TMP=str(private), TEMP=str(private))
            print('[%d/%d] %s' % (index, len(m['translation_units']), unit['source']), flush=True)
            receipt['compiles'].append(run(command, tree / m['compile_directory'], env, private / 'compile.log'))

    linker = m['linker']
    original_link = vs8 / 'VC/bin/x86_amd64/link.exe'
    linkbin = work / 'linker'
    linkbin.mkdir()
    for name in linker['support_files']:
        target = linkbin / name.removeprefix('VC/bin/x86_amd64/')
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(vs8 / name, target)
    patched = link64.patched_linker(original_link.read_bytes(), linker['pools'], linker['text_swaps'], linker['xdata_swaps'])
    (linkbin / 'link.exe').write_bytes(patched)
    if sha(linkbin / 'link.exe') != linker['patched_sha256']:
        raise RuntimeError('The patched linker differs from the recorded one')

    response = list(m['link_flags'])
    response += ['/MANIFESTFILE:' + str(out / 'cod2rad64.exe.manifest'), '/OUT:' + str(out / 'cod2rad64.exe'),
                 '/PDB:' + str(out / 'cod2rad64.pdb'), '/MAP:' + str(out / 'cod2rad64.map')]
    response += ['/LIBPATH:' + pattern.format(**values) for pattern in m['library_dirs']]
    response += [str(objects / name) for name in m['link_order']]
    response += m['libraries']
    rsp = out / 'link.rsp'
    rsp.write_text('\n'.join('"' + value + '"' if ' ' in value else value for value in response) + '\n', encoding='ascii')
    print('Linking %d objects' % len(m['link_order']), flush=True)
    env = dict(base_env, PATH=str(linkbin) + ';' + str(vs8 / 'Common7/IDE'), TMP=str(work), TEMP=str(work))
    code = link64.run_pinned(linkbin / 'link.exe', out, rsp, linker['pools'], env, out / 'link.log')
    receipt['link'] = dict(exit=code, patched_linker_sha256=linker['patched_sha256'])
    if code:
        raise RuntimeError('Link failed (%d): %s\n%s' % (code, out / 'link.log', (out / 'link.log').read_text(errors='replace')[-12000:]))
    receipt['manifest_tool'] = run([str(vs8 / 'VC/bin/mt.exe'), '-nologo', '-manifest', str(out / 'cod2rad64.exe.manifest'),
                                    '-outputresource:' + str(out / 'cod2rad64.exe') + ';#1'], out, base_env, out / 'mt.log')
    raw = out / 'cod2rad64.exe'
    receipt.update(raw_sha256=sha(raw), object_hashes={u['obj']: sha(objects / u['obj']) for u in m['translation_units']})
    if args.identical:
        before = raw.read_bytes(); after = apply_policy(before, m['metadata'])
        changes = {i for i, (a, b) in enumerate(zip(before, after)) if a != b}
        if len(before) != len(after) or not changes <= metadata_offsets(before, m['metadata']):
            raise RuntimeError('Metadata restoration changed an unauthorized byte')
        image = out / 'cod2rad64_identical.exe'; image.write_bytes(after)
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
    except (OSError, ValueError, RuntimeError) as error:
        print('ERROR: ' + str(error), file=sys.stderr, flush=True)
        sys.exit(1)
