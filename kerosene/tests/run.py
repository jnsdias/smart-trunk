"""Runs the tests outside the game: python kerosene/tests/run.py <zig> <luau.exe>"""
import pathlib, subprocess, sys, tempfile

here = pathlib.Path(__file__).parent
work = here.parent / "build"
work.mkdir(exist_ok=True)
zig, luau = sys.argv[1:3]
exe = work / "tests.exe"
subprocess.run([zig, "c++", "-target", "x86_64-windows-gnu", "-std=c++17", "-O1", "-g", "-DVICEHOOK_BUILDING", "-I", here.parent / "sdk",
                "-I", here.parent / "sdk/inc", here / "tests.cpp", "-o", exe], check=True)
with tempfile.TemporaryDirectory() as tmp:
    tmp = pathlib.Path(tmp)
    core = (here.parent.parent / "scripts/lib/smart_trunk_core.luau").read_text(encoding="utf8")
    (tmp / "cases.luau").write_text(f"local Core = (function()\n{core}\nend)()\n" + (here / "cases.luau").read_text(encoding="utf8"), encoding="utf8")
    (tmp / "cases.txt").write_text(subprocess.run([luau, tmp / "cases.luau"], check=True, capture_output=True, text=True).stdout)
    sys.exit(subprocess.run([exe, tmp / "cases.txt", str(tmp) + "\\"]).returncode)
