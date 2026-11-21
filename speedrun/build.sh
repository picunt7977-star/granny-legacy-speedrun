#!/bin/bash
# Сборка спидран-мода (version.dll) и установка в папку игры
set -e
cd "$(dirname "$0")"
GAME="$HOME/Games/granny-legacy/Granny_Legacy"
llvm-dlltool -m i386:x86-64 -d kernel32.def -l kernel32.lib
llvm-dlltool -m i386:x86-64 -d user32.def -l user32.lib
clang --target=x86_64-pc-windows-msvc -O2 -ffreestanding -fno-builtin -fno-stack-protector -mno-stack-arg-probe -Wall -Wno-misleading-indentation -c speedrun.c -o speedrun.obj
lld-link /dll /nodefaultlib /entry:DllMain /def:version.def /out:version.dll speedrun.obj kernel32.lib user32.lib
[ "$1" = "install" ] && cp version.dll "$GAME/version.dll.new" && mv -f "$GAME/version.dll.new" "$GAME/version.dll" && echo "установлено в $GAME"
[ -f "$GAME/speedrun.ini" ] || cp speedrun.ini "$GAME/speedrun.ini"
# ./build.sh dist — обновить version.dll в архиве для Windows (dist/GrannySpeedrunMod.zip)
if [ "$1" = "dist" ] && [ -d "$HOME/Games/granny-legacy/dist/GrannySpeedrunMod" ]; then
    cp version.dll "$HOME/Games/granny-legacy/dist/GrannySpeedrunMod/version.dll"
    (cd "$HOME/Games/granny-legacy/dist" && rm -f GrannySpeedrunMod.zip && python3 -c "
import zipfile,os
with zipfile.ZipFile('GrannySpeedrunMod.zip','w',zipfile.ZIP_DEFLATED) as z:
    [z.write('GrannySpeedrunMod/'+f, f) for f in os.listdir('GrannySpeedrunMod')]
") && echo "архив для Windows обновлён"
fi
