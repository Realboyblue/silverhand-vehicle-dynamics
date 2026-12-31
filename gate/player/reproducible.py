# SPDX-License-Identifier: MIT
"""Give the locally linked unsigned x64 DLL a deterministic COFF timestamp."""
from pathlib import Path
import struct,sys
def normalize(path):
    data=bytearray(path.read_bytes())
    pe=struct.unpack_from('<I',data,60)[0]
    optional=pe+24
    if (data[:2]!=b'MZ' or data[pe:pe+6]!=b'PE\0\0\x64\x86' or
        struct.unpack_from('<H',data,optional)[0]!=0x20b or
        struct.unpack_from('<I',data,optional+64)[0] or
        struct.unpack_from('<Q',data,optional+112+4*8)[0]):
        raise ValueError('Expected newly linked unsigned PE32+ with no checksum')
    struct.pack_into('<I',data,pe+8,0)
    path.write_bytes(data)
if __name__=='__main__':normalize(Path(sys.argv[1]))
