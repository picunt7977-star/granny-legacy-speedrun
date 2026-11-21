#!/usr/bin/env python3
"""Оценка сидов Granny: Legacy для спидрана.

Берёт seeds_<менеджер>.txt (пишет сканер мода по F9) и sm_data.json (головоломки, предметы из сцены),
для каждого сида считает длину маршрута: кровать → все нужные предметы (+ то, что нужно, чтобы
достать их из головоломок) → выход. Длина — горизонталь + штраф за смену этажа.

  python3 eval.py <seeds_файл> [--route door|car|sewer|all] [--top 15] [--nocode]
"""
import json, sys, os, math, itertools, argparse

HERE = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.expanduser("~/Games/granny-legacy/Granny_Legacy")

START = (13.75, 21.03, -7.16)                     # PlayerStartPos (кровать, 2 этаж)
EXITS = {
    "door": (-0.53, 13.26, 13.93),                # ExitDoor
    "car": (2.82, 3.08, 0.0),                     # Car (гараж)
    "sewer": (26.76, 5.52, -36.85),               # EscapeSpiderCellarTrigger (труба)
}
# что нужно для каждого выхода (по requiredEscape менеджеров и подсказкам "I need ...")
ROUTES = {
    "door": ["Pliers", "MasterKey", "Hammer", "PDKey", "Code"],
    "car": ["CarKey", "CarBattery", "Engine", "Gas", "SparkPlug", "Wrench"],
    "sewer": ["ChainCutter", "WoodenStick", "RustyKey"],
}
FLOOR_PENALTY = 2.5     # метр по вертикали = 2.5 м пути (лестницы, обходы)
PUZZLE_COST = 6.0       # открыть головоломку/замок — условные метры
MELON_COST = 12.0       # разбить арбуз


def dist(a, b):
    return math.hypot(a[0] - b[0], a[2] - b[2]) + abs(a[1] - b[1]) * FLOOR_PENALTY


def puzzle_at(pos, puzzles):
    for p in puzzles:
        if p["pos"] and dist(pos, p["pos"]) < 0.6 and abs(pos[1] - p["pos"][1]) < 0.6:
            return p
    return None


def needed(route_items, items, puzzles):
    """Замыкание: нужные предметы + требования головоломок, в которых они лежат.
    Возвращает {предмет: (позиция, [предметы-предпосылки], доп.стоимость)}."""
    need, stack = {}, list(route_items)
    while stack:
        it = stack.pop()
        if it in need or it not in items: continue
        pos, _ = items[it]
        p = puzzle_at(pos, puzzles)
        pre, extra = [], 0.0
        if p:
            pre = list(p["required"]); extra = MELON_COST if p["name"] == "Melon" else PUZZLE_COST
        need[it] = (pos, pre, extra)
        stack.extend(pre)
    return need


def best_path(need, exit_pos):
    """Точный перебор порядка (с предпосылками) — до 9 предметов; иначе жадно."""
    names = list(need)
    n = len(names)
    idx = {nm: i for i, nm in enumerate(names)}
    pre = [[idx[q] for q in need[nm][1] if q in idx] for nm in names]
    pos = [need[nm][0] for nm in names]
    extra = [need[nm][2] for nm in names]
    # DP по подмножествам
    INF = 1e18
    full = (1 << n) - 1
    dp = [[INF] * n for _ in range(1 << n)]
    par = [[-1] * n for _ in range(1 << n)]
    for i in range(n):
        if not pre[i]:
            dp[1 << i][i] = dist(START, pos[i]) + extra[i]
    for mask in range(1 << n):
        row = dp[mask]
        for i in range(n):
            c = row[i]
            if c >= INF: continue
            for j in range(n):
                if mask >> j & 1: continue
                if any(not (mask >> q & 1) for q in pre[j]): continue
                nc = c + dist(pos[i], pos[j]) + extra[j]
                m2 = mask | 1 << j
                if nc < dp[m2][j]:
                    dp[m2][j] = nc; par[m2][j] = i
    best, last = INF, -1
    for i in range(n):
        c = dp[full][i] + dist(pos[i], exit_pos)
        if c < best: best, last = c, i
    order, mask = [], full
    while last >= 0:
        order.append(names[last]); pl = par[mask][last]; mask ^= 1 << last; last = pl
    return best, order[::-1]


def quick_bound(need, exit_pos):
    """Быстрая прикидка для отсева: жадный маршрут (ближайший доступный предмет), с учётом замков."""
    left = dict(need); cur = START; cost = 0.0; got = set()
    while left:
        best = None
        for k, (pos, pre, extra) in left.items():
            if any(q in left for q in pre if q in need): continue
            d = dist(cur, pos) + extra
            if best is None or d < best[0]: best = (d, k)
        if best is None: return 1e18          # цикл в замках
        cost += best[0]; cur = left.pop(best[1])[0]
    return cost + dist(cur, exit_pos)


def iter_rows(path, data):
    """Построчно (файл может быть на сотни МБ): (менеджер, sm, генератор (сид, items))."""
    mgr = os.path.basename(path)[len("seeds_"):-4]
    sm = data[mgr]
    go2item = {i["go"].replace(" ", "_"): i["itemName"] for i in sm["items"] if i}
    f = open(path)
    names = [go2item.get(h, h) for h in f.readline().split()[1:]]

    def gen():
        with f:
            for line in f:
                p = line.split()
                if len(p) != len(names) + 1: continue
                items = {}
                for n, v in zip(names, p[1:]):
                    x, y, z, act = v.split(",")
                    items[n] = ((int(x) / 100, int(y) / 100, int(z) / 100), act)
                yield int(p[0]), items
    return mgr, sm, names, gen()


def evaluate(path, routes=None, nocode=False, top=10, cand_n=300):
    """{маршрут: [(путь, сид, порядок, need), ...]} — лучшие сиды по каждому выходу."""
    import heapq
    data = json.load(open(os.path.join(HERE, "sm_data.json")))
    mgr, sm, names, rows = iter_rows(path, data)
    puzzles = sm["puzzles"]
    req = {}
    for r in routes or list(ROUTES):
        nc = nocode or mgr.endswith("_1.0")   # в 1.0 кодового замка на двери нет
        rq = [x for x in ROUTES[r] if not (nc and x == "Code")]
        if all(x in names for x in rq): req[r] = rq
    if len(names) < 10: cand_n = max(cand_n, 3000)   # мало предметов — точный перебор дешёвый, берём больше кандидатов
    heaps = {r: [] for r in req}              # max-heap по грубой оценке (храним -qb)
    n = 0
    for seed, items in rows:
        n += 1
        for r, rq in req.items():
            nd = needed(rq, items, puzzles)
            qb = quick_bound(nd, EXITS[r])
            h = heaps[r]
            if len(h) < cand_n: heapq.heappush(h, (-qb, seed, nd))
            elif -h[0][0] > qb: heapq.heapreplace(h, (-qb, seed, nd))
    out = {}
    for r, h in heaps.items():
        res = []
        for _, seed, nd in h:
            cost, order = best_path(nd, EXITS[r])
            if cost < 1e17: res.append((cost, seed, order, nd))
        res.sort(key=lambda t: t[0])
        out[r] = res[:top]
    return mgr, n, out


def fmt(cost, seed, order, nd):
    locked = [f"{k}<-{'+'.join(v[1])}" for k, v in nd.items() if v[1]]
    return f"сид {seed:>7}  путь ≈ {cost:6.1f}  порядок: {' → '.join(order)}" + (f"  [в замках: {', '.join(locked)}]" if locked else "")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("file")
    ap.add_argument("--route", default="all")
    ap.add_argument("--top", type=int, default=10)
    ap.add_argument("--nocode", action="store_true", help="дверь без кодового замка (лёгкая сложность)")
    a = ap.parse_args()
    mgr, n, out = evaluate(a.file, None if a.route == "all" else [a.route], a.nocode, a.top)
    print(f"{mgr}: {n} сидов")
    for r, res in out.items():
        print(f"\n=== {r.upper()} ===")
        for t in res: print("  " + fmt(*t))


if __name__ == "__main__":
    main()
