"""Runs the tests outside the game: python build.py && python tests/run.py <luau.exe> <VISE's menu_bridge.luau>

The mod is run as it is, against a stand-in for VISE and the game's inventory (tests/tests.luau).
"""
import pathlib, subprocess, sys, tempfile

here = pathlib.Path(__file__).parent
scripts = here.parent / "scripts"
read = lambda p: pathlib.Path(p).read_text(encoding="utf8")
bundle = "local SOURCES = {}\n"
for name, path in {"core": scripts / "lib/smart_trunk_core.luau", "main": here.parent / "dist/smart_trunk.luau", "menu": sys.argv[2]}.items():
    # Each file becomes a function that gets its globals from the test
    bundle += f"SOURCES.{name} = function(vise, require)\n{read(path)}\nend\n"
# "export type" is only allowed at the top level
bundle = bundle.replace("export type", "type") + read(here / "tests.luau")
with tempfile.TemporaryDirectory() as tmp:
    file = pathlib.Path(tmp) / "bundle.luau"
    file.write_text(bundle, encoding="utf8")
    sys.exit(subprocess.run([sys.argv[1], str(file)]).returncode)
