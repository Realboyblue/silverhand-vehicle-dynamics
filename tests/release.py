# SPDX-License-Identifier: MIT
"""Check this exact candidate and rehearse the documented two-folder upgrade in a sandbox."""
import hashlib
from pathlib import Path
import shutil
import sys
import tempfile
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import package

ZIP = '38a39110099acfff047951e54fc82d57e0e01eb147aabcbd3c6c128421bbed69'
DLL = 'dfcba2c2126d908acbac67aa98900ef9d30aaa800b7ce74b124e3d2be04c7a15'
CET = 'bin/x64/plugins/cyber_engine_tweaks/mods/SilverhandDynamics'
NATIVE = 'red4ext/plugins/SilverhandDynamics'
DOCS = 'SilverhandDynamics'
ROOTS = (CET, NATIVE)
FILES = {f'{CET}/init.lua', f'{CET}/profile', f'{DOCS}/Guide.md'}
FILES.update(f'{NATIVE}/{name}' for name in (
    'SilverhandDynamics.dll', 'LICENSE', 'RED4ext.SDK-LICENSE.md', 'Flight-LICENSE.md',
    'Jolt-LICENSE.txt', 'Handling-LICENSE.txt'))
FILES.update(f'{DOCS}/notices/{name}.txt' for name in (
    'Zig', 'MinGW-w64', 'libcxx', 'libcxxabi', 'libunwind'))


def verify(path):
    if hashlib.sha256(path.read_bytes()).hexdigest() != ZIP:
        raise ValueError('unexpected release digest')
    with ZipFile(path) as z:
        if z.namelist() != sorted(FILES) or z.testzip():
            raise ValueError('unexpected release contents')
        if any(i.external_attr >> 16 != 0o100644 for i in z.infolist()):
            raise ValueError('unexpected entry permissions')
        data = {p: z.read(p) for p in FILES}
    if hashlib.sha256(data[f'{NATIVE}/SilverhandDynamics.dll']).hexdigest() != DLL:
        raise ValueError('not the approved native library')
    if data[f'{CET}/init.lua'] != package.script() or data[f'{CET}/profile'] != b'street\n':
        raise ValueError('adapter or profile mismatch')
    for name, src in [('Guide.md', ROOT), ('LICENSE', ROOT), ('Jolt-LICENSE.txt', package.SRC),
                      ('Flight-LICENSE.md', package.SRC), ('Handling-LICENSE.txt', package.SRC)]:
        if data[f'{DOCS if name == "Guide.md" else NATIVE}/{name}'] != (src/name).read_bytes():
            raise ValueError('source mismatch: '+name)
    return data


def write(tree, relative, content):
    path = tree/relative
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open('xb') as f:
        f.write(content)


def image(base):
    return {p.relative_to(base): p.read_bytes() for p in base.rglob('*') if p.is_file()}


def stage(tree, data):
    for root in ROOTS:
        target = tree/root
        if target.exists() or any(p.is_symlink() for p in (target, *target.parents)):
            raise FileExistsError(target)
    for name, content in data.items():
        if name.startswith(tuple(root+'/' for root in ROOTS)):
            write(tree, name, content)


def rehearse(path):
    data = verify(path)
    # All writes, including the rollback drill, stay under the disposable root.
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        tree = work/'test'
        for path in ('bin/x64/plugins/cyber_engine_tweaks/bindings.json',
                     'red4ext/plugins/other/other.dll', 'test-profile/progress'):
            write(tree, path, b'unrelated')
        before = image(tree)
        stage(tree, data)
        active = image(tree)
        if any(active[Path(p)] != v for p,v in data.items() if not p.startswith(DOCS+'/')):
            raise ValueError('installation mismatch')
        for i, root in enumerate(ROOTS):
            shutil.move(tree/root, work/f'removed-{i}')
        if image(tree) != before:
            raise ValueError('uninstall changed unrelated files')

        # Either half of a previous installation must block the whole copy.
        for i, root in enumerate(ROOTS):
            shutil.move(work/f'removed-{i}', tree/root)
            partial = image(tree)
            try:
                stage(tree, data)
            except FileExistsError:
                pass
            else:
                raise ValueError('partial installation overwritten')
            if image(tree) != partial:
                raise ValueError('partial install changed')
            shutil.move(tree/root, work/f'removed-{i}')

        for root in ROOTS:
            write(tree, root+'/old', b'prior build')
        old = image(tree)
        for i, root in enumerate(ROOTS):
            shutil.move(tree/root, work/f'backup-{i}')
        stage(tree, data)
        # Include candidate-generated files in the moved-out version.
        write(tree, CET+'/status', b'inactive\n')
        write(tree, CET+'/geometry', b'test\n')
        for i, root in enumerate(ROOTS):
            shutil.move(tree/root, work/f'candidate-{i}')
            shutil.move(work/f'backup-{i}', tree/root)
        if image(tree) != old:
            raise ValueError('prior version not restored')
    print('Beta digest, 14 members, RC1 DLL, Street source, isolated install and rollback passed.')


if __name__ == '__main__':
    rehearse(Path(sys.argv[1]))
