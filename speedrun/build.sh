#!/bin/bash
# Сборка спидран-мода (version.dll) и установка в папку игры
set -eu
cd "$(dirname "$0")"
GAME="${GAME:-$HOME/Games/granny-legacy/Granny_Legacy}"
llvm-dlltool -m i386:x86-64 -d kernel32.def -l kernel32.lib
llvm-dlltool -m i386:x86-64 -d user32.def -l user32.lib
# Таблицы Win64 unwind обязательны: исключения IL2CPP проходят через наши хуки.
clang --target=x86_64-pc-windows-msvc -funwind-tables -O2 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -Wall -Wno-misleading-indentation -c speedrun.c -o speedrun.obj
lld-link /timestamp:0 /dll /nodefaultlib /entry:DllMain /def:version.def /out:version.dll speedrun.obj kernel32.lib user32.lib
case "${1:-build}" in
 build) ;;
 install)
    test -f "$GAME/Granny Legacy.exe"
    if test -f "$GAME/version.dll"; then
        cp -p "$GAME/version.dll" "$(mktemp "$GAME/version.dll.backup.XXXXXX")"
    fi
    tmp=$(mktemp "$GAME/version.dll.XXXXXX")
    cp version.dll "$tmp"
    mv "$tmp" "$GAME/version.dll"
    test -f "$GAME/speedrun.ini" || cp speedrun.ini "$GAME/speedrun.ini"
    ;;
 dist)
    mkdir -p ../dist
    python3 - <<'PY'
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import hashlib
out=Path('../dist/GrannySpeedrunMod.zip')
with ZipFile(out,'w',ZIP_DEFLATED) as z:
    z.write('../docs/finish.svg','docs/finish.svg')
    for f in ('version.dll','speedrun.ini','../README.md'):
        z.write(f,Path(f).name)
    for f in ('granny','pace.py','media.py','run-record.py','bright-watch.py','bright.frag'):
        z.write(f,'tools/speedrun/'+f)
    for f in ('autobest.py','eval.py','sm_data.json'):
        z.write('../seeds/'+f,'tools/seeds/'+f)
out.with_suffix('.zip.sha256').write_text(hashlib.sha256(out.read_bytes()).hexdigest()+'  '+out.name+'\n')
PY
    ;;
 *) echo "Usage: $0 [build|install|dist]" >&2; exit 2 ;;
esac
