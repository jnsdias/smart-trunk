"""Joins the mod into one file, dist/smart_trunk.luau, and packs the download: python build.py"""
import pathlib, re, zipfile

here = pathlib.Path(__file__).parent
read = lambda p: (here / p).read_text(encoding="utf8")
main, core = read("scripts/smart_trunk.luau"), read("scripts/lib/smart_trunk_core.luau")

def swap(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)

main = swap(main, 'local Core = require("smart_trunk_core")\n',
            f"local Core = (function() -- scripts/lib/smart_trunk_core.luau\n{core}end)()\n")
main = swap(main, 'local Screen = require("smart_trunk_screen")\n',
            f"local Screen = (function() -- scripts/lib/smart_trunk_screen.luau\n{read('scripts/lib/smart_trunk_screen.luau')}end)()\n")
main = swap(main, 'Core.Pictures = require("smart_trunk_pictures")\n',
            f"Core.Pictures = (function() -- scripts/lib/smart_trunk_pictures.luau\n{read('scripts/lib/smart_trunk_pictures.luau')}end)()\n")
main = swap(main, '''-- Install: copy smart_trunk.luau to VISE's "scripts" folder and the files of lib to "scripts/lib".''',
            '''-- Install: copy this file to VISE's "scripts" folder. Made by build.py, change the files in scripts/ instead.''')
licence = "".join(f"-- {line}".rstrip() + "\n" for line in read("LICENSE").splitlines())
(here / "dist").mkdir(exist_ok=True)
(here / "dist/smart_trunk.luau").write_text(main + "\n" + licence, encoding="utf8", newline="\n")

# The download: VISE Manager and a plain extraction both put the mod into "scripts"; it skips the .txt files.
version = re.search(r"smart_trunk[^\n]*?(\d+\.\d+\.\d+(?:-beta\.\d+)?)|(\d+\.\d+\.\d+(?:-beta\.\d+)?)", main)
version = version[1] or version[2]
with zipfile.ZipFile(here / f"dist/smart_trunk-{version}.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for name, path in {"scripts/smart_trunk.luau": "dist/smart_trunk.luau", "LICENSE.txt": "LICENSE"}.items():
        info = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)) # the same input always gives the same zip
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, (here / path).read_bytes())
