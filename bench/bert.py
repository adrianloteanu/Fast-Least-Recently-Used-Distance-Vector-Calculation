"""Read the first 3M addresses of bert_v.trace from its ZIP or stdin."""
import contextlib
import struct
import sys
import zipfile


def extract(f):
    pack = struct.Struct("<Q").pack
    write = sys.stdout.buffer.write
    for _ in range(3_000_000):
        fields = f.readline().split()
        if len(fields) != 5:
            raise ValueError("expected five fields and at least 3M records")
        write(pack(int(fields[2])))


with contextlib.ExitStack() as stack:
    data = sys.stdin.buffer
    if len(sys.argv) > 1:
        archive = stack.enter_context(zipfile.ZipFile(sys.argv[1]))
        data = stack.enter_context(archive.open("bert_v.trace"))
    extract(data)
