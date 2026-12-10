from __future__ import annotations
import contextlib, hashlib, json, os, re
from pathlib import Path
import subprocess, time
HIDDEN = 0x08004000 if os.name == "nt" else 0


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for chunk in iter(lambda: f.read(1048576), b''):
            h.update(chunk)
    return h.hexdigest()

def input_path(root, relative):
    """Find Windows SDK/tool files on case-sensitive Wine hosts as well."""
    path = root
    for part in Path(relative).parts:
        candidate = path / part
        if not candidate.exists() and path.is_dir():
            matches = [p for p in path.iterdir() if p.name.lower() == part.lower()]
            if len(matches) == 1:
                candidate = matches[0]
        path = candidate
    return path

def record(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')

def verify_files(root, files):
    for name, expected in files.items():
        path = input_path(root, name)
        if not path.is_file() or sha(path) != expected:
            raise ValueError('Pinned input missing or different: ' + str(path))

def run(command, cwd, env, log, timeout=600):
    start = time.monotonic()
    done = subprocess.run(command, cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, creationflags=HIDDEN, timeout=timeout)
    text = done.stdout.decode('mbcs' if os.name == 'nt' else 'utf-8', 'replace')
    log.write_text(text, encoding='utf-8')
    result = dict(command=command, cwd=str(cwd), exit=done.returncode, seconds=round(time.monotonic() - start, 3))
    record(log.with_suffix('.json'), result)
    if done.returncode:
        raise RuntimeError('Tool failed (%d): %s\n%s' % (done.returncode, log, text[-12000:]))
    return result

def normalized_target(path):
    return os.path.normcase(os.path.normpath(str(path).removeprefix('\\\\?\\')))

@contextlib.contextmanager
def owned_link(link, target, wine=False):
    """Refuse every pre-existing link or directory; remove only our unchanged link."""
    if os.path.lexists(link):
        raise RuntimeError('Refusing existing %s; it is not owned by this build' % link)
    if wine:
        link.symlink_to(target, target_is_directory=True)
    else:
        done = subprocess.run(['cmd.exe', '/d', '/c', 'mklink', '/J', str(link), str(target)], capture_output=True, creationflags=HIDDEN)
        if done.returncode:
            raise RuntimeError('Cannot create guarded junction: ' + done.stdout.decode('mbcs', 'replace'))
    expected = normalized_target(target)
    try:
        if normalized_target(os.readlink(link)) != expected:
            raise RuntimeError('New junction has an unexpected target: ' + str(link))
        yield link
    finally:
        if os.path.lexists(link):
            if normalized_target(os.readlink(link)) != expected:
                raise RuntimeError('Junction ownership changed; leaving it untouched: ' + str(link))
            if wine:
                link.unlink()
            else:
                os.rmdir(link)

@contextlib.contextmanager
def project_tree(stage, src_root, wine_prefix=None, reuse=True):
    """Make the staged tree available as E:\\projects\\cod2src, the folder the originals were compiled in: SUBST E: to
    the stage if the drive letter is free, else a junction under E:\\projects. An existing E:\\projects\\cod2src is used only
    if it is a junction to this checkout's src folder; anything else is refused, never changed."""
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
        if not reuse or tree.resolve() != Path(src_root).resolve():
            raise RuntimeError('Refusing existing source junction: ' + str(tree) + (' (this build compiles a patched copy of src; remove the junction first)' if not reuse else ''))
        try:
            yield tree, logical_tree, True
        finally:
            if os.readlink(tree) != target or tree.resolve() != Path(src_root).resolve():
                raise RuntimeError('Project junction changed; it was left untouched')
        return
    parent = drive / 'projects'
    if parent.is_dir():
        with owned_link(tree, stage / 'projects/cod2src', wine=wine_prefix is not None):
            yield tree, logical_tree, False
    else:
        with owned_link(parent, stage / 'projects', wine=wine_prefix is not None):
            yield tree, logical_tree, False


def apply_patch(root, data, prefix=''):
    """Apply a unified diff (as written by difflib) to the files under root. Every context and removed line must match
    exactly at its recorded position; anything else stops the build. Line endings are kept byte for byte. File names in
    the patch must start with prefix, which is removed."""
    lines = data.splitlines(keepends=True)
    patched = []
    i = 0
    while i < len(lines):
        if not lines[i].startswith(b'--- a/'):
            i += 1
            continue
        name = lines[i][6:].rstrip(b'\r\n').decode('ascii')
        if not lines[i + 1].startswith(b'+++ b/' + name.encode('ascii')) or not name.startswith(prefix):
            raise ValueError('Malformed patch header for ' + name)
        i += 2
        path = root / name.removeprefix(prefix)
        if not path.resolve().is_relative_to(Path(root).resolve()):
            raise ValueError('Patch names a file outside the stage: ' + name)
        old = path.read_bytes().splitlines(keepends=True)
        new, pos = [], 0
        while i < len(lines) and lines[i].startswith(b'@@ '):
            m = re.match(rb'@@ -(\d+)(?:,(\d+))? \+\d+(?:,(\d+))? @@', lines[i])
            if not m:
                raise ValueError('Malformed hunk header in ' + name)
            start = int(m.group(1)) - (0 if m.group(2) == b'0' else 1)
            if start < pos:
                raise ValueError('Overlapping hunks in ' + name)
            new += old[pos:start]
            pos = start
            old_left = int(m.group(2) or 1)
            new_left = int(m.group(3) or 1)
            i += 1
            while old_left or new_left or (i < len(lines) and lines[i].startswith(b'\\')):
                tag, text = lines[i][:1], lines[i][1:]
                i += 1
                if tag == b'\\':
                    continue
                if i < len(lines) and lines[i].startswith(b'\\'):
                    text = text[:-1]  # the line has no line ending in the file
                if tag not in (b' ', b'-', b'+'):
                    raise ValueError('Malformed hunk in ' + name)
                if tag != b'+':
                    old_left -= 1
                    if pos >= len(old) or old[pos] != text:
                        raise ValueError('Patch does not apply to %s at line %d' % (name, pos + 1))
                    pos += 1
                if tag != b'-':
                    new_left -= 1
                    new.append(text)
                if old_left < 0 or new_left < 0:
                    raise ValueError('Hunk longer than its header in ' + name)
        new += old[pos:]
        path.write_bytes(b''.join(new))
        patched.append(name)
    return patched
