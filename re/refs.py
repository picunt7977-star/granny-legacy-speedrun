# refs.py <точное имя объекта>... — какие скрипты ссылаются на объект/его компоненты
import sys, struct
from common import *
targets = {}
for pid, o in OBJ.items():
    if o.type.name != "GameObject": continue
    g = o.read()
    if g.m_Name in sys.argv[1:]:
        targets[pid] = g.m_Name
        for c in g.m_Component: targets[c.component.path_id] = g.m_Name + "(" + OBJ[c.component.path_id].type.name + ")"
for pid, o in OBJ.items():
    if o.type.name != "MonoBehaviour": continue
    b = o.get_raw_data()
    for i in range(0, len(b) - 12, 4):
        fid, p = struct.unpack_from('<iq', b, i)
        if fid == 0 and p in targets:
            r, go, en, sc = mb_raw(o)
            print(f"{scripts.get(sc[1])} on {tpath(transform_of_go(go[1]))[:90]} off={i} -> {targets[p]}")
