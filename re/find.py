# find.py <regex> — объекты сцены по имени: активность, позиция, компоненты, путь
import sys, re
from common import *
pat = re.compile(sys.argv[1], re.I)
for pid, o in OBJ.items():
    if o.type.name != "GameObject": continue
    g = o.read()
    if not pat.search(g.m_Name): continue
    tid = transform_of_go(pid)
    if not tid: continue
    print(f"{int(g.m_IsActive)} {g.m_Name[:34]:34s} {comps(pid)}  {tpath(tid)[:110]}")
