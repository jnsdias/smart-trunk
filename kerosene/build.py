"""Builds dist/SmartTrunk.asi: python kerosene/build.py [zig]. Needs Zig 0.17 (ziglang.org), nothing else."""
import pathlib, subprocess, sys

here = pathlib.Path(__file__).parent
dist = here.parent / "dist"
work = here / "build"
zig = sys.argv[1] if len(sys.argv) > 1 else "zig"
dist.mkdir(exist_ok=True)
work.mkdir(exist_ok=True)
subprocess.run([zig, "dlltool", "-m", "i386:x86-64", "-d", here / "sdk/ViceHook.def", "-l", work / "libViceHook.a"], check=True)
subprocess.run([zig, "c++", "-target", "x86_64-windows-gnu", "-std=c++17", "-O2", "-fno-exceptions", "-Wall", "-Wextra", "-shared", "-s",
                "-I", here / "sdk", "-I", here / "sdk/inc", here / "src/smart_trunk.cpp", work / "libViceHook.a", "-o", work / "SmartTrunk.asi"], check=True)
(dist / "SmartTrunk.asi").write_bytes((work / "SmartTrunk.asi").read_bytes())
print(dist / "SmartTrunk.asi")
