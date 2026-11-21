#!/usr/bin/env python3
# Осветляющий шейдер Hyprland, пока активно окно Granny: Legacy (при выходе выключает)
# + подсказки спидран-мода (Пробел/R) через hyprctl notify
import os, socket, subprocess, sys, json, signal
AUTOBEST = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "seeds", "autobest.py")

SHADER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "bright.frag")
GAME_PID = int(sys.argv[1]) if len(sys.argv) > 1 else 0
BRIGHT = os.environ.get("GRANNY_HYPRBRIGHT") is not None  # яркость теперь делает мод; шейдер Hyprland — только по запросу
LOG = os.path.expanduser("~/Games/granny-legacy/Granny_Legacy/speedrun.log")
NOTES = {}  # подсказки теперь рисует HUD в самой игре
try: log_pos = os.path.getsize(LOG)
except OSError: log_pos = 0

def check_log():
    """Подсказки по событиям мода (мод пишет их в speedrun.log)."""
    global log_pos
    try:
        size = os.path.getsize(LOG)
        if size < log_pos: log_pos = 0
        if size == log_pos: return
        with open(LOG, "rb") as f:
            f.seek(log_pos); new = f.read().decode(errors="replace"); log_pos = size
    except OSError:
        return
    for line in new.splitlines():
        if line.startswith("AUTOSCAN done token="):   # мод досканировал — считаем маршруты
            subprocess.Popen([sys.executable, AUTOBEST, line.split("=", 1)[1].strip()],
                             stdout=subprocess.DEVNULL, stderr=open(LOG + ".eval.err", "w"))
        msg = NOTES.get(line.strip())
        if msg:
            subprocess.run(["hyprctl", "notify", "1", "3500", "rgb(7fc8ff)", msg],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

def hypr_eval(code):
    subprocess.run(["hyprctl", "eval", code], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

state = None
def set_on(on):
    global state
    if not BRIGHT: on = False
    if on == state: return
    state = on
    hypr_eval('hl.config({decoration={screen_shader="%s"}})' % (SHADER if on else ""))

def is_game(cls, title):
    return title.startswith("Granny: Legacy") or cls == "steam_proton" and "Granny" in title

def cleanup(*_):
    set_on(False); sys.exit(0)
signal.signal(signal.SIGTERM, cleanup); signal.signal(signal.SIGINT, cleanup)

# текущее окно
try:
    a = json.loads(subprocess.run(["hyprctl", "activewindow", "-j"], capture_output=True, text=True).stdout or "{}")
    set_on(is_game(a.get("class", ""), a.get("title", "")))
except Exception:
    pass

sig = os.environ["HYPRLAND_INSTANCE_SIGNATURE"]
rt = os.environ.get("XDG_RUNTIME_DIR", f"/run/user/{os.getuid()}")
s = socket.socket(socket.AF_UNIX); s.connect(f"{rt}/hypr/{sig}/.socket2.sock"); s.settimeout(0.3)
buf = b""
try:
    while True:
        if GAME_PID and not os.path.exists(f"/proc/{GAME_PID}"): break
        check_log()
        try: chunk = s.recv(4096)
        except socket.timeout: continue
        if not chunk: break
        buf += chunk
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            ev, _, data = line.decode(errors="replace").partition(">>")
            if ev == "activewindow":
                cls, _, title = data.partition(",")
                set_on(is_game(cls, title))
finally:
    set_on(False)
