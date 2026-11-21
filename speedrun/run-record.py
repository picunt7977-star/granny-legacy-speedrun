#!/usr/bin/env python3
# Автозапись ранов Granny: Legacy (Linux/Hyprland). Запускается лаунчером granny вместе с игрой.
# Пишет каждую попытку с момента пробуждения (gpu-screen-recorder, кодирование на CPU),
# по событиям спидран-мода в speedrun.log:
#   wake start   — новая попытка: начинаем запись (прошлую незаконченную — в корзину)
#   restart      — ресет (R): запись попытки удаляется
#   RUN COMPLETE — побег: дописываем ещё [record] tail секунд и сохраняем, если это PB (или любой финиш)
# Настройки — секция [record] в speedrun.ini рядом с игрой.
import configparser, datetime, json, os, re, signal, subprocess, sys, time

GAME_DIR = os.path.expanduser("~/Games/granny-legacy/Granny_Legacy")
LOG = os.path.join(GAME_DIR, "speedrun.log")
INI = os.path.join(GAME_DIR, "speedrun.ini")
GAME_PID = int(sys.argv[1]) if len(sys.argv) > 1 else 0


def load_cfg():
    c = configparser.ConfigParser(strict=False, inline_comment_prefixes=(";",), comment_prefixes=(";", "#"))
    try:
        c.read(INI, encoding="utf-8")
    except configparser.Error:
        pass
    r = c["record"] if c.has_section("record") else {}
    g = lambda k, d: (r.get(k, d) or d).strip()
    return {
        "enabled": g("enabled", "0") == "1",
        "keep": g("keep", "pb"),                       # pb — только личные рекорды, finished — все финиши
        "dir": os.path.expanduser(g("dir", "~/Videos/Granny")),
        "size": g("size", "1280x720"),                 # 0 — как экран
        "fps": g("fps", "60"),
        "quality": g("quality", "medium"),
        "audio": g("audio", "1") == "1",
        "tail": float(g("tail", "5")),
    }


CFG = load_cfg()
TMP = os.path.join(CFG["dir"], ".tmp")


def prep_tmp():
    global TMP
    TMP = os.path.join(CFG["dir"], ".tmp")
    os.makedirs(TMP, exist_ok=True)


prep_tmp()
# хвосты от прошлого запуска
for f in os.listdir(TMP):
    try: os.remove(os.path.join(TMP, f))
    except OSError: pass


def note(msg):
    print(time.strftime("%H:%M:%S"), msg, flush=True)


def monitor():
    try:
        ms = json.loads(subprocess.run(["hyprctl", "monitors", "-j"], capture_output=True, text=True).stdout)
        for m in ms:
            if m.get("focused"): return m["name"]
        return ms[0]["name"]
    except Exception:
        return "screen"


class Rec:
    def __init__(self):
        self.path = os.path.join(TMP, "attempt_%d.mp4" % int(time.time() * 1000))
        cmd = ["gpu-screen-recorder", "-w", monitor(), "-encoder", "cpu", "-k", "h264",
               "-f", CFG["fps"], "-q", CFG["quality"], "-c", "mp4", "-o", self.path]
        if CFG["size"] not in ("0", ""):
            cmd[3:3] = ["-s", CFG["size"]]
        if CFG["audio"]:
            cmd[-2:-2] = ["-a", "default_output"]
        self.proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.finished = False
        self.stop_at = None
        self.name = None
        note("rec start")

    def discard(self):
        try: self.proc.kill(); self.proc.wait(5)
        except Exception: pass
        try: os.remove(self.path)
        except OSError: pass
        note("rec discarded")

    def finalize(self):
        try:
            self.proc.send_signal(signal.SIGINT)
            self.proc.wait(15)
        except Exception:
            self.proc.kill()
        if self.name and os.path.exists(self.path):
            dst = os.path.join(CFG["dir"], self.name)
            os.replace(self.path, dst)
            note("saved " + dst)
        else:
            try: os.remove(self.path)
            except OSError: pass
            note("rec not kept")


RE_DONE = re.compile(r"RUN COMPLETE (\S+) (\S+) cat=(\S+) pb=(\d)")
cur = None
try: pos = os.path.getsize(LOG)
except OSError: pos = 0


def on_line(line):
    global cur
    line = line.strip()
    if line == "wake start":
        global CFG
        if cur: (cur.finalize if cur.finished else cur.discard)()
        cur = None
        CFG = load_cfg()  # включить/выключить и прочее можно прямо в игре (меню Insert)
        if CFG["enabled"]:
            prep_tmp()
            cur = Rec()
    elif line == "restart":
        if cur: (cur.finalize if cur.finished else cur.discard)()
        cur = None
    else:
        m = RE_DONE.match(line)
        if m and cur and not cur.finished:
            t, ending, cat, pb = m.groups()
            cur.finished = True
            cur.stop_at = time.time() + CFG["tail"]
            if pb == "1" or CFG["keep"] == "finished":
                stamp = datetime.datetime.now().strftime("%Y-%m-%d %H-%M")
                cur.name = "%s%s %s %s %s.mp4" % ("PB " if pb == "1" else "", cat, t.replace(":", "-"), ending, stamp)


def alive():
    if not GAME_PID: return True
    try: os.kill(GAME_PID, 0); return True
    except OSError: return False


note("run-record: watching, enabled=%s, keep=%s, dir=%s" % (CFG["enabled"], CFG["keep"], CFG["dir"]))
try:
    while alive():
        try:
            size = os.path.getsize(LOG)
            if size < pos: pos = 0
            if size > pos:
                with open(LOG, "rb") as f:
                    f.seek(pos); data = f.read(); pos = size
                for ln in data.decode(errors="replace").splitlines():
                    on_line(ln)
        except OSError:
            pass
        if cur and cur.stop_at and time.time() >= cur.stop_at:
            cur.finalize(); cur = None
        time.sleep(0.1)
finally:
    if cur: (cur.finalize if cur.finished else cur.discard)()
