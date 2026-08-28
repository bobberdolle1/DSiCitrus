import os
import subprocess
from pathlib import Path

project_root = Path(__file__).parent.resolve()
source_dir = project_root / "source"
include_dir = project_root / "include"
build_dir = project_root / "build"
build_dir.mkdir(parents=True, exist_ok=True)

dkp_root = Path("C:/devkitPro")
gcc_bin = dkp_root / "devkitARM" / "bin" / "arm-none-eabi-gcc.exe"
ndstool_bin = dkp_root / "tools" / "bin" / "ndstool.exe"
arm7_bin = dkp_root / "libnds" / "default.elf"   # classic ARM7 (libnds 0.7.4)
icon_bmp = project_root / "icon.bmp"

cflags = [
    "-march=armv5te", "-mtune=arm946e-s", "-fomit-frame-pointer", "-ffast-math",
    "-mthumb", "-mthumb-interwork",
    "-g", "-Wall", "-O2", "-D__NDS__", "-DARM9",
    "-I" + str(dkp_root / "libnds18" / "include"),
    "-I" + str(include_dir),
]

ldflags = [
    "-specs=" + str(dkp_root / "devkitARM" / "arm-none-eabi" / "lib" / "ds_arm9.specs"),
    "-g", "-mthumb", "-mthumb-interwork",
    "-L" + str(dkp_root / "libnds18" / "lib"),
    "-lnds9",
]

env = os.environ.copy()
env["DEVKITPRO"] = str(dkp_root)
env["DEVKITARM"] = str(dkp_root / "devkitARM")

c_files = list(source_dir.glob("*.c"))
obj_files = []

for c_file in c_files:
    obj_file = build_dir / (c_file.stem + ".o")
    print(f"Compiling {c_file.name} -> {obj_file.name}...")
    res = subprocess.run([str(gcc_bin)] + cflags + ["-c", str(c_file), "-o", str(obj_file)], capture_output=True, text=True, env=env)
    if res.returncode != 0:
        print(f"Error compiling {c_file.name}:\n{res.stderr}")
        exit(1)
    obj_files.append(obj_file)

elf_file = build_dir / "DSiCitrus.elf"
print(f"Linking objects -> {elf_file.name}...")
res = subprocess.run([str(gcc_bin)] + [str(o) for o in obj_files] + ldflags + ["-o", str(elf_file)], capture_output=True, text=True, env=env)
if res.returncode != 0:
    print(f"Error linking {elf_file.name}:\n{res.stderr}")
    exit(1)

nds_file = project_root / "DSiCitrus.nds"
print(f"Packaging NDS ROM -> {nds_file.name}...")
cmd = [
    str(ndstool_bin),
    "-c", str(nds_file),
    "-9", str(elf_file),
    "-7", str(arm7_bin),
    "-h", "0x200",
    "-g", "DSI0", "00", "DSiCitrus",
    "-b", str(icon_bmp), "DSiCitrus;LCD De-Yellowing;Vyacguru / libnds"
]
res = subprocess.run(cmd, capture_output=True, text=True, env=env)
if res.returncode != 0:
    print(f"Error packaging {nds_file.name}:\n{res.stderr}")
    exit(1)

print(f"Build complete! Output: {nds_file} ({nds_file.stat().st_size} bytes)")
