# Разбор сцены Granny: Legacy (UnityPy): объекты, пути, мировые координаты
import UnityPy, struct
import numpy as np
D = "/home/alex/Games/granny-legacy/Granny_Legacy/Granny Legacy_Data/"
env = UnityPy.load(D + "globalgamemanagers", D + "globalgamemanagers.assets", D + "level1", D + "sharedassets1.assets")
L = [f for n, f in env.files.items() if n.endswith("level1")][0]
OBJ = L.objects
scripts = {}
for obj in env.objects:
    if obj.type.name == "MonoScript":
        scripts[obj.path_id] = obj.read().m_ClassName

class R:
    def __init__(s, b): s.b = b; s.p = 0
    def al(s): s.p = (s.p + 3) & ~3
    def i32(s): v = struct.unpack_from('<i', s.b, s.p)[0]; s.p += 4; return v
    def f32(s): v = struct.unpack_from('<f', s.b, s.p)[0]; s.p += 4; return v
    def u8(s): v = s.b[s.p]; s.p += 1; return v
    def boolA(s): v = s.u8(); s.al(); return bool(v)
    def i64(s): v = struct.unpack_from('<q', s.b, s.p)[0]; s.p += 8; return v
    def pptr(s): fid = s.i32(); pid = s.i64(); return (fid, pid)
    def str(s): n = s.i32(); v = s.b[s.p:s.p + n].decode('utf8', 'replace'); s.p += n; s.al(); return v

def mb_raw(obj):
    r = R(obj.get_raw_data())
    go = r.pptr(); en = r.boolA(); sc = r.pptr(); name = r.str()
    return r, go, en, sc
def script_of(obj): return scripts.get(mb_raw(obj)[3][1])
def go_name(pid): return OBJ[pid].read().m_Name
def transform_of_go(pid):
    for c in OBJ[pid].read().m_Component:
        o = OBJ.get(c.component.path_id)
        if o and o.type.name in ("Transform", "RectTransform"): return c.component.path_id
def quat_mat(q):
    x, y, z, w = q
    return np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)], [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)], [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])
_wp = {}
def world_pos(tid):
    if tid in _wp: return _wp[tid]
    t = OBJ[tid].read()
    lp = np.array([t.m_LocalPosition.x, t.m_LocalPosition.y, t.m_LocalPosition.z])
    lr = quat_mat((t.m_LocalRotation.x, t.m_LocalRotation.y, t.m_LocalRotation.z, t.m_LocalRotation.w))
    ls = np.array([t.m_LocalScale.x, t.m_LocalScale.y, t.m_LocalScale.z])
    par = t.m_Father.path_id
    if par == 0: res = (lp, lr, ls)
    else:
        pp, pr, ps = world_pos(par)
        res = (pp + pr @ (ps * lp), pr @ lr, ps * ls)
    _wp[tid] = res; return res
def tpath(tid):
    names = []
    while tid:
        t = OBJ[tid].read(); names.append(go_name(t.m_GameObject.path_id)); tid = t.m_Father.path_id
    return "/".join(reversed(names))
def comps(pid):
    out = []
    for c in OBJ[pid].read().m_Component:
        o = OBJ.get(c.component.path_id)
        if not o or o.type.name == "Transform": continue
        out.append("MB:" + str(script_of(o)) if o.type.name == "MonoBehaviour" else o.type.name)
    return out
