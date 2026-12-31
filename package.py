# SPDX-License-Identifier: MIT
"""Build a standalone runtime archive. No game installation is touched."""
import argparse
import hashlib
from pathlib import Path
from zipfile import ZipFile,ZipInfo,ZIP_DEFLATED

HERE=Path(__file__).resolve().parent
SRC=HERE/'gate/player'
CET='bin/x64/plugins/cyber_engine_tweaks/mods/SilverhandDynamics/'
PLUGIN='red4ext/plugins/SilverhandDynamics/'

def script():
    # Only share the record allowlist and file helpers. No garage, practice
    # geometry, simulated input, save navigation, overlay or driver host.
    registry=(SRC/'garage.lua').read_text().split('local function mount')[0]
    registry=registry.replace('-- Private course only. Spawn a stationary test car in front of the parked Hoon.','-- Player record allowlist')
    base=(SRC/'init.lua').read_text()
    line='    if PlayerPuppet.GetSceneTier(player)==1 then garage(dt,player,car) end\n'
    if base.count(line)!=1:raise ValueError('unexpected selector call')
    rig="    if readOne('rig') then requested='rig';initial='rig' end\n"
    if base.count(rig)!=1 or base.count("audit=readOne('audit')~=nil")!=1:
        raise ValueError('unexpected private flags')
    body=registry+'\n'+base.replace(line,'').replace(rig,'').replace("audit=readOne('audit')~=nil","audit=false")
    if any(x in body for x in ('DynamicEntitySpec','Game.GetMountingFacility','garage(','/home/',
                               "readOne('rig')","readOne('audit')")):
        raise ValueError('unexpected private fixture')
    return body.encode()

def build(folder,destination,setting='street'):
    if setting not in ('classic','street','sport'):
        raise ValueError('invalid public profile')
    checksum=destination.with_suffix('.zip.sha256')
    if destination.suffix!='.zip' or checksum.exists() or checksum.is_symlink():
        raise ValueError('use a fresh .zip destination')
    if folder.is_symlink() or (folder/'notices').is_symlink():
        raise ValueError('use a real build directory')
    files={CET+'init.lua':script(), CET+'profile':(setting+'\n').encode(),
           'SilverhandDynamics/Guide.md':(HERE/'Guide.md').read_bytes()}
    for f in ('SilverhandDynamics.dll','LICENSE','RED4ext.SDK-LICENSE.md','Flight-LICENSE.md','Jolt-LICENSE.txt','Handling-LICENSE.txt'):
        src=folder/f
        if src.is_symlink() or not src.is_file():raise ValueError(f)
        files[PLUGIN+f]=src.read_bytes()
    dll=files[PLUGIN+'SilverhandDynamics.dll']
    if len(dll)<64 or not dll.startswith(b'MZ'):
        raise ValueError('expected Windows DLL')
    pe=int.from_bytes(dll[60:64],'little')
    if dll[pe:pe+6]!=b'PE\0\0\x64\x86' or any(dll[pe+8:pe+12]):
        raise ValueError('expected normalized x64 image')
    for marker in (b'/home/',b'/tmp/',b'/mnt/',b'/root/',b'.pdb',b'\\Users\\'):
        if marker in dll or marker.decode().encode('utf-16-le') in dll:
            raise ValueError('Debug metadata in the distribution build')
    for name in ('Zig','MinGW-w64','libcxx','libcxxabi','libunwind'):
        path=folder/'notices'/(name+'.txt')
        if path.is_symlink() or not path.is_file():raise ValueError(path)
        files['SilverhandDynamics/notices/'+path.name]=path.read_bytes()
    for f in ('Flight-LICENSE.md','Handling-LICENSE.txt','Jolt-LICENSE.txt'):
        if files[PLUGIN+f]!=(SRC/f).read_bytes():raise ValueError('notice mismatch: '+f)
    if files[PLUGIN+'LICENSE']!=(HERE/'LICENSE').read_bytes() or not all(files.values()):
        raise ValueError('missing or incorrect licence')
    with ZipFile(destination,'x') as z:
        for key,blob in sorted(files.items()):
            entry=ZipInfo(key);entry.external_attr=0o100644<<16
            z.writestr(entry,blob,compress_type=ZIP_DEFLATED,compresslevel=9)
    with ZipFile(destination) as z:
        if z.testzip() or z.namelist()!=sorted(files) or any(z.read(k)!=v for k,v in files.items()):
            raise ValueError('archive verification failed')
    digest=hashlib.sha256(destination.read_bytes()).hexdigest()
    with checksum.open('x') as f:
        f.write(f'{digest}  {destination.name}\n')
    print(digest,destination.name)
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('folder',type=Path)
    parser.add_argument('destination',type=Path)
    parser.add_argument('--profile',choices=['classic','street','sport'],default='street')
    a=parser.parse_args()
    build(a.folder,a.destination,a.profile)
