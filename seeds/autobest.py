#!/usr/bin/env python3
"""Вызывается сторожем после автоскана мода: оценивает все seeds_*.txt и пишет
best_seeds.ini (его читает мод) и best_seeds.txt (для человека) в папку игры.
  python3 autobest.py <токен>"""
import os, sys, glob, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from eval import evaluate, fmt

GAME = os.environ.get("GRANNY_DIR") or os.path.expanduser("~/Games/granny-legacy/Granny_Legacy")
RU = {"door": "дверь", "car": "машина", "sewer": "канализация"}
TAG = {"_1.0": ("v0", "1.0"), "_Normal": ("v8", "1.8"), "_More": ("extras", "1.8 + Extras")}


def key_of(mgr):
    for suf, kv in TAG.items():
        if mgr.endswith(suf): return kv
    if "_1." in mgr:                      # _1.1 … _1.7
        n = mgr.rsplit("_1.", 1)[1]
        return f"v{n}", f"1.{n}"
    return None, mgr


def main():
    token = sys.argv[1] if len(sys.argv) > 1 else "0"
    ini, txt = ["[best]"], [f"Лучшие сиды Granny: Legacy — {time.strftime('%d.%m %H:%M')}",
                            "Оценка — длина пути кровать → предметы → выход (метры, с учётом этажей и замков).", ""]
    for path in sorted(glob.glob(os.path.join(GAME, "seeds_*.txt"))):
        mgr, n, out = evaluate(path)
        key, tag = key_of(mgr)
        txt.append(f"===== {tag}  ({n} сидов) =====")
        best = None
        for r, res in out.items():
            if not res: continue
            txt.append(f"  {RU.get(r, r)}:")
            txt += ["    " + fmt(*t) for t in res[:5]]
            if best is None or res[0][0] < best[0]: best = (res[0][0], res[0][1], r)
            if key: ini.append(f"{key}_{r}={res[0][1]}")
        if best and key:
            ini.append(f"{key}={best[1]}")
            txt.append(f"  >>> ставится автоматически: {best[1]} ({RU.get(best[2], best[2])}, ≈{best[0]:.0f} м)")
        txt.append("")
    ini.append(f"stamp={token}")          # последним — мод ждёт именно его
    with open(os.path.join(GAME, "best_seeds.txt"), "w") as f: f.write("\n".join(txt) + "\n")
    tmp = os.path.join(GAME, "best_seeds.ini.tmp")
    with open(tmp, "w", newline="\r\n") as f: f.write("\n".join(ini) + "\n")
    os.replace(tmp, os.path.join(GAME, "best_seeds.ini"))
    print("\n".join(txt))


if __name__ == "__main__":
    main()
