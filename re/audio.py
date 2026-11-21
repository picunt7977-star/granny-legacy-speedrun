from common import *
import re
clips = {o.path_id: o.read().m_Name for o in env.objects if o.type.name == "AudioClip"}
pat = re.compile(r'(?i)hit|kill|bat|smack|punch|knock|dead|death|gameover|caught|jump|scare|bonk|attack', re.I)
for pid, o in OBJ.items():
    if o.type.name != "AudioSource": continue
    a = o.read()
    clip = clips.get(a.m_audioClip.path_id, "-") if a.m_audioClip.path_id else "-"
    goid = a.m_GameObject.path_id
    path = tpath(transform_of_go(goid))
    if pat.search(clip) or pat.search(path):
        print(f"{clip[:30]:30s} vol={a.m_Volume:.2f} {path[:120]}")
