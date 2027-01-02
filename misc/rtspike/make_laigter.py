#!/usr/bin/env python3
"""Builds Laigter, the program export_scene.py --laigter runs, from its submodule.

The submodule stays as upstream has it: iocod's fixes (code/thirdparty/laigter-iocod.patch) go on
a copy in the build folder. Needs git and Qt 6; on Windows, a Visual Studio x64 command prompt.
"""
import argparse
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SUBMODULE = os.path.join('code', 'thirdparty', 'laigter')
PATCH = os.path.join(ROOT, 'code', 'thirdparty', 'laigter-iocod.patch')


def patched_copy(source, patch, copy):
    shutil.rmtree(copy, ignore_errors=True)
    shutil.copytree(source, copy, ignore=shutil.ignore_patterns('.git'))
    # the copy may lie inside iocod's checkout: keep git from taking it for a part of it
    environment = dict(os.environ, GIT_CEILING_DIRECTORIES=os.path.dirname(os.path.abspath(copy)))
    subprocess.run(['git', 'apply', '--ignore-whitespace', os.path.abspath(patch)], cwd=copy,
                   env=environment, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', help='folder to build in')
    build = os.path.abspath(parser.parse_args().build)
    source = os.path.join(ROOT, SUBMODULE)
    if not os.path.exists(os.path.join(source, 'laigter.pro')):
        subprocess.run(['git', 'submodule', 'update', '--init', SUBMODULE], cwd=ROOT, check=True)
    qmake = shutil.which('qmake6') or shutil.which('qmake-qt6') or shutil.which('qmake')
    if not qmake:
        sys.exit('qmake of Qt 6 is not in the PATH')
    os.makedirs(build, exist_ok=True)

    # copy again only when the submodule or the patch moved, so that make can skip what it built
    commit = subprocess.run(['git', 'rev-parse', 'HEAD'], cwd=source, capture_output=True,
                            text=True, check=True).stdout
    with open(PATCH, encoding='utf-8') as patch:
        wanted = commit + patch.read()
    copy, stamp = os.path.join(build, 'src'), os.path.join(build, 'src.stamp')
    made = None
    if os.path.exists(stamp):
        with open(stamp, encoding='utf-8') as old:
            made = old.read()
    if made != wanted:
        patched_copy(source, PATCH, copy)
        with open(stamp, 'w', encoding='utf-8') as out:
            out.write(wanted)

    subprocess.run([qmake, os.path.join(copy, 'laigter.pro')], cwd=build, check=True)
    make = ['nmake'] if os.name == 'nt' else ['make', f'-j{os.cpu_count()}']
    subprocess.run(make, cwd=build, check=True)
    program = os.path.join(build, 'release', 'laigter.exe') if os.name == 'nt' else \
        os.path.join(build, 'laigter')
    if os.name == 'nt':  # puts the Qt DLLs beside it
        subprocess.run([shutil.which('windeployqt') or 'windeployqt', program], check=True)
    print(program)


if __name__ == '__main__':
    main()
