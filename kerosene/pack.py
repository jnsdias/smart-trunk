"""Packs dist/SmartTrunk.asi for players, laid out like the mods folder: python kerosene/pack.py <version>"""
import pathlib, sys, zipfile

here = pathlib.Path(__file__).parent
root = here.parent
files = {"SmartTrunk.asi": root / "dist/SmartTrunk.asi", "LICENSE.txt": root / "LICENSE"}
files |= {f"licenses/{p.name}": p for p in sorted((here / "sdk").glob("LICENSE-*.txt"))}
out = root / f"dist/SmartTrunk-Kerosene-{sys.argv[1]}.zip"
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for name, path in files.items():
        info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))  # the same input always gives the same zip
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, path.read_bytes())
print(out)
