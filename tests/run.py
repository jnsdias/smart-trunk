"""Runs the tests outside the game: python build.py && python tests/run.py <luau.exe> <VISE's menu_bridge.luau>

The mod is run as it is, against a stand-in for VISE and the game's inventory (tests/tests.luau).
"""
import pathlib, re, subprocess, sys, tempfile

GROUPS = 4
here = pathlib.Path(__file__).parent
scripts = here.parent / "scripts"
read = lambda p: pathlib.Path(p).read_text(encoding="utf8")
bundle = "local SOURCES = {}\n"
for name, path in {"core": scripts / "lib/smart_trunk_core.luau", "pictures": scripts / "lib/smart_trunk_pictures.luau", "main": here.parent / "dist/smart_trunk.luau", "menu": sys.argv[2],
                   **{p.stem: p for p in pathlib.Path(sys.argv[2]).parent.glob("ui_kit*.luau")}}.items():
    # Each file becomes a function that gets its globals from the test
    bundle += f"SOURCES.{name} = function(vise, require)\nlocal os, io, debug_ = nil, nil, nil -- VISE has none\n{read(path)}\nend\n"
# "export type" is only allowed at the top level
bundle = bundle.replace("export type", "type") + read(here / "tests.luau")
with tempfile.TemporaryDirectory() as tmp:
    runs = []
    for group in range(GROUPS):  # at the same time
        file = pathlib.Path(tmp) / f"group{group}.luau"
        file.write_text(f"local GROUP, GROUPS = {group}, {GROUPS}\n" + bundle, encoding="utf8")
        runs.append(subprocess.Popen([sys.argv[1], str(file)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT))
    outputs = [run.communicate()[0].decode("utf8", "replace") for run in runs]
print("".join(outputs))
passed = [re.search(r"(\d+) of (\d+) tests passed", out) for out in outputs]
good = all(passed) and not any(run.returncode for run in runs) and sum(int(p[1]) for p in passed) == int(passed[0][2])
print(f"{passed[0][2]} tests passed" if good else "FAILED")
sys.exit(not good)
