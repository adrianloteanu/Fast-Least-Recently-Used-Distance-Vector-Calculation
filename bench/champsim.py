"""Extract data-line prefixes of public ChampSim files. Build the helper first.
See https://zenodo.org/records/10960004 (Dimitrios Chasapis, CC BY 4.0).
"""
import lzma
import pathlib
import subprocess
import sys

selection = ["600.perlbench_s-1273B", "603.bwaves_s-1080B", "605.mcf_s-1152B", "657.xz_s-2302B"]
outdir = pathlib.Path(sys.argv[1])
for name in sys.argv[2:] or selection:
    assert name in selection
    path = outdir / (name + ".bin")
    if path.exists() and path.stat().st_size == 80_000_000:
        continue
    print("Extracting", name, flush=True)
    url = "https://zenodo.org/records/10960004/files/" + name + ".champsimtrace.xz"
    with subprocess.Popen(["curl", "-fsSL", "--max-time", "150", url],
                          stdout=subprocess.PIPE) as fetch, path.with_suffix(".partial").open("wb") as out:
        try:
            with lzma.open(fetch.stdout) as xz, subprocess.Popen(
                    ["./ldv-champsim", "10000000"], stdin=subprocess.PIPE, stdout=out) as extract:
                try:
                    while extract.poll() is None:
                        chunk = xz.read(1024 * 1024)
                        if not chunk:
                            break
                        extract.stdin.write(chunk)
                except BrokenPipeError:
                    pass
        finally:
            fetch.terminate()
    if extract.returncode or path.with_suffix(".partial").stat().st_size != 80_000_000:
        raise ValueError("Short prefix " + name)
    path.with_suffix(".partial").replace(path)
