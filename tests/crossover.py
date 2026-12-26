"""Compare the general suffix-scan nodes and verify the adjacent shortcut."""
import struct
import subprocess


def scan(a, b, n):
    # A node is a 1-based heap index, before LDV's two-slot offset.
    if b == a + 1:
        yield n + b
        return
    first, stop = 2 * (a + 1), 2 * (b + 1)
    while first < stop:
        step = first & -first
        yield (2 * n + first) // step
        first += step


def ascent(a, b, n):
    old, new = n + a, n + b
    while old != new:
        if not old & 1:
            yield old + 1
        old >>= 1
        new >>= 1


def run():
    checked = 0
    for depth in range(1, 11):
        n = 1 << depth
        for b in range(n):
            for a in range(b + 1):
                x, y = tuple(scan(a, b, n)), tuple(ascent(a, b, n))
                if b == a + 1:
                    # The whole subtree to the right of this leaf is still empty.
                    assert len(x) == len(y) == 1 and x[0] == n + b
                    assert y[0] * (n // (1 << (y[0].bit_length() - 1))) == x[0]
                else:
                    assert x == y
                checked += 1
    print('Equivalent live counter coverage for', checked, 'leaf pairs')
    b = struct.pack("<8Q", 1, 2, 64, 128, 192, 256, 0, 320)
    assert subprocess.check_output(['./ldv-champsim', '7'], input=b+b) == struct.pack('<7Q', 3, 4, 5, 1, 2, 3, 4)
    for name, n in [('local', 64), ('warm', 4096)]:
        assert subprocess.check_output(['./ldv-generate', name, '9000']) == subprocess.check_output(
            ['./ldv-generate', 'hot', '9000', str(n), '42'])
    print('ChampSim and seed-42 generator fixtures passed')


if __name__ == '__main__':
    run()
