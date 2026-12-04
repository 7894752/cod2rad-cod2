from __future__ import annotations
import contextlib, hashlib, json, os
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
