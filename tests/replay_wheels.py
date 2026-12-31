# SPDX-License-Identifier: MIT
"""Pipe one uninterrupted experimental Hoon trace to wheel_replay."""
from pathlib import Path
import csv, sys

def write(path):
    with path.with_suffix('.wheels').open() as f:
        patches={row[0]:row[5::6] for row in csv.reader(f)}
    with path.open() as stream:
        for row in csv.reader(stream):
            if row[2]!='Hoon' or row[0] not in patches:
                raise ValueError('Need matched Hoon wheel and force streams')
            print(*(row[i] for i in (3,4,5,1,6,11,12,9)),*patches[row[0]])

if __name__=='__main__':write(Path(sys.argv[1]))
