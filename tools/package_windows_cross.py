"""Assemble a Windows x64 prototype on a non-Windows Qt build host."""
import argparse
import re
import shutil
import subprocess
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("--exe", type=Path, required=True)
parser.add_argument("--qt", type=Path, required=True)
parser.add_argument("--dest", type=Path, required=True)
parser.add_argument("--prefix", default="x86_64-w64-mingw32-")
args = parser.parse_args()
dest = args.dest
dest.mkdir(parents=True, exist_ok=False)
shutil.copy2(args.exe, dest / "DeskPetYard.exe")
for folder, names in {
    "platforms": ["qwindows", "qoffscreen"],
    "sqldrivers": ["qsqlite"],
    "styles": ["qmodernwindowsstyle"],
    "networkinformation": ["qnetworklistmanager"],
}.items():
    target = dest / "plugins" / folder
    target.mkdir(parents=True)
    for name in names:
        dll = args.qt / "plugins" / folder / (name + ".dll")
        if dll.exists():
            shutil.copy2(dll, target)
        elif folder in ("platforms", "sqldrivers"):
            raise SystemExit(f"Required plugin missing: {dll}")

for module in ["QtQuick", "QtQml", "QtQml/Models", "QtQml/WorkerScript", "QtQml/Base"]:
    source = args.qt / "qml" / module
    if not source.is_dir():
        continue
    target = dest / "qml" / module
    target.mkdir(parents=True, exist_ok=True)
    for file in source.iterdir():
        if file.is_file() and (file.name == "qmldir" or file.suffix in (".dll", ".qml", ".js")):
            shutil.copy2(file, target)

(dest / "qt.conf").write_text("[Paths]\nPrefix=.\nPlugins=plugins\nQmlImports=qml\n",encoding="utf8")
available = {p.name.lower():p for p in (args.qt / "bin").glob("*.dll")}
# Prefer the cross compiler's C++ runtime: the app and Qt share the same ABI,
# but a newer compiler may reference additional symbols.
runtime_names = ["libstdc++-6.dll","libgcc_s_seh-1.dll","libwinpthread-1.dll"]
for name in runtime_names:
    path = subprocess.check_output([args.prefix+"g++","-print-file-name="+name],text=True).strip()
    if Path(path).is_file():
        available[name] = Path(path)
runtime_bin = available["libstdc++-6.dll"].resolve().parent.parent / "bin"
for name in runtime_names:
    if (runtime_bin / name).is_file():
        available[name] = runtime_bin / name
queue = list(dest.rglob("*.dll")) + list(dest.glob("*.exe"))
copied = {p.name.lower() for p in queue}
while queue:
    binary = queue.pop()
    headers = subprocess.check_output([args.prefix+"objdump","-p",str(binary)],text=True)
    for name in re.findall(r"DLL Name:\s*([^\s]+)",headers):
        lower = name.lower()
        if lower in copied:
            continue
        lib = available.get(lower)
        if lib:
            copied.add(lower)
            target = dest / lib.name
            shutil.copy2(lib,target)
            queue.append(target)
        elif lower.startswith(("qt6", "libgcc", "libstdc", "libwinpthread")):
            raise SystemExit(f"Unresolved dependency: {binary} -> {name}")
print(f"Windows bundle: {len(copied)} binaries")
notices = Path(__file__).resolve().parents[1] / "packaging"
shutil.copy2(notices / "THIRD-PARTY.md", dest)
shutil.copytree(notices / "licenses", dest / "licenses")
