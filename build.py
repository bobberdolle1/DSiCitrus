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
arm7_bin = dkp_root / "calico" / "bin" / "ds7_sphynx.elf"
icon_bmp = project_root / "icon.bmp"

cflags = [
    "-march=armv5te", "-mtune=arm946e-s", "-fomit-frame-pointer", "-ffast-math",
    "-mthumb", "-mthumb-interwork",
    "-g", "-Wall", "-O2",
    "-D__NDS__", "-DARM9",
    f"-I{dkp_root}/libnds/include",
    f"-I{dkp_root}/calico/include",
    f"-I{include_dir}",
]

ldflags = [
    f"-specs={dkp_root}/calico/share/ds9.specs",
    "-g", "-mthumb", "-mthumb-interwork",
    f"-L{dkp_root}/libnds/lib",
    f"-L{dkp_root}/calico/lib",
    "-lnds9",
    "-lcalico_ds9",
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
