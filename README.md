# Granny: Legacy — спидран-мод

Прокси `version.dll` для Granny: Legacy (Unity IL2CPP). Написан на C без CRT, собирается clang + lld-link под Linux.

## Скачать

Готовая сборка — в [Releases](../../releases): `GrannySpeedrunMod.zip` (version.dll + speedrun.ini + инструкция).

Установка: положи `version.dll` и `speedrun.ini` в папку с `Granny Legacy.exe`. Удаление — удали `version.dll`.

## Что умеет

- Таймер рана (берётся с таймера самой игры), сплиты по предметам, клавиши и мышь на экране
- Экран RUN COMPLETE: время, личный рекорд, концовка, версия, сложность, сид; история в `runs.txt`, рекорды в `pb.ini`
- Пробел — быстрый подъём с кровати, R — рестарт рана
- Прицел как в Minecraft, растяг 4:3, яркость через цветокоррекцию игры (`[` и `]` в игре), без лимита FPS
- F9 — автоподбор сидов (сканирует сиды родным генератором игры, `seeds/autobest.py` выбирает лучшие)

Все настройки — в `speedrun/speedrun.ini`.

> Раны с модом на speedrun.com не засчитываются (ускорение подъёма, растяг и т.п.). Для зачётных ранов удали `version.dll`.

## Сборка

Нужны `clang`, `lld`, `llvm` (llvm-dlltool).

```sh
cd speedrun
./build.sh          # собрать version.dll
./build.sh install  # собрать и положить в папку игры
./build.sh dist     # обновить архив для Windows
```

Путь к игре задаётся переменной `GAME` в `build.sh`.

## Структура

- `speedrun/` — исходники мода (`speedrun.c` — хуки IL2CPP, `hud.h` — HUD на Unity UI, `extras.h` — финиш/прицел/яркость, `auto.h` + `scan.h` — скан сидов)
- `seeds/` — оценка и выбор сидов по результатам скана
- `re/` — скрипты разбора сцены через UnityPy
