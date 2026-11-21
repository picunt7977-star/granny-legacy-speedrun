# коллайдеры, пересекающие столб над ямой в подвале
from common import *
import itertools
X0, X1, Z0, Z1, Y0, Y1 = -6.4, -4.2, -15.0, -8.0, 2.5, 8.6
meshes = {}
for pid, o in OBJ.items():
    if o.type.name != "GameObject": continue
    g = o.read(); tid = transform_of_go(pid)
    if not tid: continue
    p, rot, sc = world_pos(tid)
    for c in g.m_Component:
        co = OBJ.get(c.component.path_id)
        if not co or "Collider" not in co.type.name: continue
        d = co.read()
        if co.type.name == "BoxCollider":
            sz = np.array([d.m_Size.x, d.m_Size.y, d.m_Size.z]); ce = np.array([d.m_Center.x, d.m_Center.y, d.m_Center.z])
        elif co.type.name == "MeshCollider" and d.m_Mesh.path_id:
            try:
                m = d.m_Mesh.read(); b = m.m_LocalAABB
                ce = np.array([b.m_Center.x, b.m_Center.y, b.m_Center.z]); sz = 2 * np.array([b.m_Extent.x, b.m_Extent.y, b.m_Extent.z])
            except Exception: continue
        else: continue
        pts = np.array([p + rot @ (sc * (ce + sz * np.array(s) / 2)) for s in itertools.product([-1, 1], repeat=3)])
        mn, mx = pts.min(0), pts.max(0)
        if mx[0] < X0 or mn[0] > X1 or mx[2] < Z0 or mn[2] > Z1 or mx[1] < Y0 or mn[1] > Y1: continue
        if (mx - mn).max() > 40: continue  # гигантские — не то
        print(f"{int(g.m_IsActive)} trig={int(d.m_IsTrigger)} {co.type.name[:4]} {g.m_Name[:30]:30s} min{mn.round(2)} max{mx.round(2)} L{g.m_Layer}  {tpath(tid)[:90]}")
