"""Extract all object IDs from libCacheSim's twitter_cluster52_10m.csv.zst."""
import io
import struct
import sys
import zstandard

with io.BufferedReader(zstandard.open(sys.argv[1], "rb")) as source:
    if not source.readline().startswith(b"# time, object,"):
        raise ValueError("expected libCacheSim Twitter CSV header")
    pack = struct.Struct("<Q").pack
    write = sys.stdout.buffer.write
    for line in source:
        write(pack(int(line.split(b",", 2)[1])))
