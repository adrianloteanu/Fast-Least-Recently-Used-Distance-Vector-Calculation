"""Exercise actual stdin pipes, regular files, and error handling."""
import pathlib
import select
import struct
import subprocess
import sys
import tempfile

exe = sys.argv[1]


def run(*args, data=b"", ok=True):
    p = subprocess.run([exe, *args], input=data, capture_output=True, timeout=15)
    assert (p.returncode == 0) == ok, (args, p.stderr)
    if not ok:
        assert p.returncode == 1 and p.stderr and not p.stdout, (args, p)
    return p.stdout


keys = [1, 2, 3, 1, 1, 4, 5, 2, 1]
text = b" 01\t2\r\n0x3 1 0X1 4 5 2 1"
raw = struct.pack("<9Q", *keys)
expected = [1, 1, 2] + [0] * 28 + [5]
result = run(data=text)
assert list(map(int, result.split())) == expected
assert run("--stream", "-f", "binary", "-", data=raw) == result
assert run("--reserve", "4", data=text) == result
assert list(map(int, run().split())) == [0] * 32
assert b"Usage:" in run("--help")
assert run(data=b"18446744073709551615 0 0xFFFFFFFFFFFFFFFF") == run(data=b"1 2 1")
for bad in [b"-1", b"+1", b"0x", b"1a", b"1,2", b"12\0", b"18446744073709551616",
            b"0x10000000000000000", b"1 2 3x"]:
    run(data=bad, ok=False)
for args in [("--format", "bad"), ("-d", "-"), ("-o",), ("--unknown",),
             ("--stream", "--reserve", "2"), ("--reserve", "0"), ("--one-based",)]:
    run(*args, ok=False)
run("-f", "binary", data=raw + b"x", ok=False)

with tempfile.TemporaryDirectory() as folder:
    path = pathlib.Path(folder)
    src, hist, debug = (path / name for name in ("src", "hist", "debug"))
    run(src, ok=False)
    src.write_bytes(raw)
    assert run("-f", "binary", src, "-d", debug) == result
    assert debug.read_bytes() == b"inf\ninf\ninf\n2\n0\ninf\ninf\n4\n3\n"
    assert run("-d", "-", "-o", hist, "--one-based", data=text).split() == [
        b"inf", b"inf", b"inf", b"3", b"1", b"inf", b"inf", b"5", b"4"]
    assert hist.read_bytes() == result
    alias = path / "alias"
    alias.symlink_to(src)
    run("-f", "binary", src, "-o", alias, ok=False)
    run("-d", alias, src, ok=False)
    assert src.read_bytes() == raw
    run("-o", hist, data=b"bad", ok=False)
    assert hist.read_bytes() == result
    src.write_bytes(raw[:-1])
    run("-f", "binary", src, ok=False)

    run("--algorithm", "invalid", data=text, ok=False)
    # Different word offsets, multiple growth events and a late reuse.
    long_trace = (raw * 1000 + struct.pack("<Q", 0) + raw * 1000 + struct.pack("<Q", 0))
    src.write_bytes(long_trace)
    reference = run("-f", "binary", "-d", debug, src)
    distances = debug.read_bytes()
    algorithms = ["baseline", "packed", "pruned", "unrolled", "packed-pruned", "combined",
                  "parent", "narrow", "wide", "neon", "neon256", "neon256-flat",
                  "compact", "compact256", "compact256-flat", "bk-stream-flat",
                  "bk-compact-flat", "fenwick-stream-flat", "fenwick-compact-flat",
                  "scan", "fused", "suffix", "deferred", "adjacent", "flat"]
    for algo in algorithms:
        args = ["--algorithm", algo, "-f", "binary", "-d", debug]
        assert run(*args, "--stream", data=long_trace) == reference
        assert debug.read_bytes() == distances
        assert run(*args, src) == reference
        assert debug.read_bytes() == distances
        assert run("--algorithm", algo, data=text) == result

    for algo in ["compact", "compact256", "compact256-flat", "bk-compact-flat",
                 "fenwick-compact-flat"]:
        for pct in ["12.5", "25", "50", "75"]:
            assert run("--algorithm", algo, "--compact-at", pct, "-f", "binary",
                       "--stream", "-d", debug, data=long_trace) == reference
            assert debug.read_bytes() == distances
    for pct in ["0", "12", "50%", "100", "inf"]:
        run("--algorithm", "compact256-flat", "--compact-at", pct, ok=False)
    run("--algorithm", "neon256-flat", "--compact-at", "25", ok=False)

    # Verify live results before EOF, including a split uint64.
    for algo in algorithms:
        for fmt, parts in [("binary", [raw[:3], raw[3:8], raw[:8]]), ("text", [b"1", b" ", b"1\n"])]:
            with subprocess.Popen([exe, "--algorithm", algo, "--stream", "-f", fmt, "--flush", "-d", "-", "-o", hist],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE) as p:
                try:
                    for part, want in zip(parts, [None, b"inf\n", b"0\n"]):
                        p.stdin.write(part)
                        p.stdin.flush()
                        if want:
                            assert select.select([p.stdout], [], [], 5)[0], "no live distance"
                            assert p.stdout.readline() == want
                    p.stdin.close()
                    assert p.wait(timeout=5) == 0
                finally:
                    if p.poll() is None:
                        p.kill()
print("CLI files, pipes, live output and invalid input passed")
