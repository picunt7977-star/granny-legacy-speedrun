// Меню настроек спидран-мода в игре: Insert — открыть/закрыть, ↑↓ — пункт, ←→ / Enter — изменить.
// Всё пишется в speedrun.ini. Что можно — применяется сразу; пункты с пометкой «R» — после рестарта (R).
// Подключается в speedrun.c после stats.h.

enum { T_HDR, T_BOOL, T_INT, T_ENUMI, T_ENUMS, T_STRETCH };
enum { F_PLAIN, F_EV, F_PCT, F_X };
typedef struct {
    int type;
    const char *sec, *key, *label;
    int def, lo, hi, step, fmt;
    const int *vals; const char *const *names; int nopt;  // T_ENUMI / T_ENUMS
    int restart;                                          // 1 — применится после R
} MI;

static const int fps_vals[] = {-1, 0, 1};
static const char *const fps_names[] = {"auto", "off", "on"};
static const int inp_vals[] = {1, 2, 0};
static const char *const inp_names[] = {"full", "compact", "off"};
static const char *const keep_vals[] = {"pb", "finished"};
static const char *const keep_names[] = {"PB only", "all finishes"};
static const char *const q_vals[] = {"medium", "high", "very_high"};
static const char *const q_names[] = {"medium", "high", "very high"};
static const char *const size_vals[] = {"1280x720", "1920x1080", "0"};
static const char *const size_names[] = {"720p", "1080p", "screen"};
static const struct { int w, h; const char *name; } STRETCH[] = {{0, 0, "off"}, {4, 3, "4:3"}, {5, 4, "5:4"}, {16, 10, "16:10"}};
#define NSTRETCH 4

static const MI MENU[] = {
    {T_HDR, 0, 0, "RUN"},
    {T_BOOL, "mod", "auto_skip", "Auto skip wake-up", 0},
    {T_INT, "mod", "skip_speed", "Wake-up skip speed", 20, 2, 50, 2, F_X},
    {T_BOOL, "finish", "screen", "Run complete screen", 1},
    {T_BOOL, "finish", "graph", "PB graph on finish", 1},
    {T_BOOL, "seeds", "auto_best", "Best seed on restart", 0},
    {T_HDR, 0, 0, "HUD"},
    {T_BOOL, "splits", "panel", "Splits panel", 1},
    {T_BOOL, "stats", "enabled", "Attempt stats", 1},
    {T_BOOL, "stats", "panel", "Stats card in bed", 1, 0, 0, 0, 0, 0, 0, 0, 1},
    {T_ENUMI, "hud", "input", "Input display", 1, 0, 0, 0, 0, inp_vals, inp_names, 3, 1},
    {T_BOOL, "hud", "fade", "Key release fade", 1, 0, 0, 0, 0, 0, 0, 0, 1},
    {T_ENUMI, "hud", "fps", "FPS counter", -1, 0, 0, 0, 0, fps_vals, fps_names, 3, 1},
    {T_HDR, 0, 0, "VIEW"},
    {T_BOOL, "crosshair", "minecraft", "Minecraft crosshair", 1, 0, 0, 0, 0, 0, 0, 0, 1},
    {T_INT, "crosshair", "size", "Crosshair size", 12, 4, 40, 2, F_PLAIN, 0, 0, 0, 1},
    {T_STRETCH, "stretch", "w", "Stretched res", 0},
    {T_INT, "bright", "exposure", "Brightness", 0, -200, 1200, 10, F_EV},
    {T_INT, "bright", "gamma", "Shadows lift", 0, -100, 100, 5, F_PLAIN},
    {T_INT, "fog", "scale", "Fog distance", 100, 0, 300, 25, F_PCT},
    {T_HDR, 0, 0, "SOUND"},
    {T_BOOL, "sound", "mute_granny_hit", "Mute Granny hit", 1, 0, 0, 0, 0, 0, 0, 0, 1},
    {T_BOOL, "sound", "mute_grandpa_hit", "Mute Grandpa hit", 0, 0, 0, 0, 0, 0, 0, 0, 1},
    {T_HDR, 0, 0, "RECORDING"},
    {T_BOOL, "record", "enabled", "Auto record runs", 1},
    {T_ENUMS, "record", "keep", "Keep videos", 0, 0, 0, 0, 0, 0, keep_names, 2},
    {T_ENUMS, "record", "size", "Video size", 0, 0, 0, 0, 0, 0, size_names, 3},
    {T_ENUMS, "record", "quality", "Video quality", 0, 0, 0, 0, 0, 0, q_names, 3},
};
#define NMENU (int)(sizeof MENU / sizeof MENU[0])
static const char *const *enums_vals(const MI *m) {
    if (m->names == keep_names) return keep_vals;
    if (m->names == size_names) return size_vals;
    return q_vals;
}

static int mn_open, mn_built, mn_sel = 1;
static void *mn_go[NMENU * 3 + 16];
static int mn_ngo;
static void *mn_lab[NMENU], *mn_val[NMENU], *mn_bg[NMENU];
static int mn_prev_keys;
static u64 mn_hold_t, mn_rep_t;
typedef void (*t_reset_aspect)(void *);
static t_reset_aspect cam_reset_aspect;

static void mn_keep(void *comp) { if (comp && mn_ngo < (int)(sizeof mn_go / sizeof mn_go[0])) mn_go[mn_ngo++] = inv(m_comp_go, comp, 0); }

// текущее значение пункта (индекс варианта для перечислений)
static int mi_get(const MI *m) {
    if (m->type == T_ENUMS) {
        char v[64];
        GetPrivateProfileStringA(m->sec, m->key, enums_vals(m)[0], v, sizeof v, g_ini);
        for (int i = 0; i < m->nopt; i++) if (streq(v, enums_vals(m)[i])) return i;
        return 0;
    }
    if (m->type == T_STRETCH) {
        int w = cfg("stretch", "w", 0), h = cfg("stretch", "h", 0);
        for (int i = 0; i < NSTRETCH; i++) if (STRETCH[i].w == w && STRETCH[i].h == h) return i;
        return 0;
    }
    int v = cfg(m->sec, m->key, m->def);
    if (m->type == T_ENUMI) { for (int i = 0; i < m->nopt; i++) if (m->vals[i] == v) return i; return 0; }
    return v;
}
static void mi_text(const MI *m, char *o) {
    int v = mi_get(m);
    switch (m->type) {
    case T_BOOL: wsprintfA(o, "%s", v ? "ON" : "OFF"); break;
    case T_ENUMI: case T_ENUMS: wsprintfA(o, "%s", m->names[v]); break;
    case T_STRETCH: wsprintfA(o, "%s", STRETCH[v].name); break;
    default:
        if (m->fmt == F_EV) { int a = v < 0 ? -v : v; wsprintfA(o, "%s%d.%02d EV", v < 0 ? "-" : "+", a / 100, a % 100); }
        else if (m->fmt == F_PCT) wsprintfA(o, v == 0 ? "no fog" : "%d%%", v);
        else if (m->fmt == F_X) wsprintfA(o, "x%d", v);
        else wsprintfA(o, "%d", v);
    }
    if (m->restart) scat(o, "  R");
}

static void wr_int(const char *sec, const char *key, int v) { char b[16]; wsprintfA(b, "%d", v); WritePrivateProfileStringA(sec, key, b, g_ini); }

// изменить пункт: dir = -1 / +1
static void mi_change(const MI *m, int dir) {
    int v = mi_get(m);
    switch (m->type) {
    case T_BOOL: v = !v; wr_int(m->sec, m->key, v); break;
    case T_INT:
        v += dir * m->step;
        if (v < m->lo) v = m->lo;
        if (v > m->hi) v = m->hi;
        wr_int(m->sec, m->key, v);
        break;
    case T_ENUMI: v = (v + dir + m->nopt) % m->nopt; wr_int(m->sec, m->key, m->vals[v]); break;
    case T_ENUMS: v = (v + dir + m->nopt) % m->nopt; WritePrivateProfileStringA(m->sec, m->key, enums_vals(m)[v], g_ini); break;
    case T_STRETCH:
        v = (v + dir + NSTRETCH) % NSTRETCH;
        wr_int("stretch", "w", STRETCH[v].w); wr_int("stretch", "h", STRETCH[v].h);
        break;
    }
    // сразу в игру — то, что можно без рестарта
    if (m->type == T_STRETCH) {
        stretch_aspect = STRETCH[v].w > 0 ? (float)STRETCH[v].w / (float)STRETCH[v].h : 0;
        if (stretch_aspect <= 0 && cam_reset_aspect) for (int i = 0; i < ncams; i++) cam_reset_aspect(cams[i]);
    } else if (streq(m->key, "auto_skip")) auto_skip = v;
    else if (streq(m->key, "skip_speed")) speed = v;
    else if (streq(m->sec, "bright") && streq(m->key, "exposure")) br_exp = v / 100.0f;
    else if (streq(m->sec, "bright") && streq(m->key, "gamma")) br_gam = v / 100.0f;
}

#define MN_W 560.0f
#define MN_ROW 26.0f
static float mn_x(void) { return -MN_W / 2; }
static float mn_y(void) { return -(NMENU * MN_ROW + 100) / 2; }

static void mn_paint_row(int i) {
    const MI *m = &MENU[i];
    if (m->type == T_HDR || !mn_val[i]) return;
    char b[64]; mi_text(m, b);
    set_text(mn_val[i], b);
    int s = i == mn_sel;
    set_color(mn_bg[i], 1, 1, 1, s ? 0.12f : 0);
    set_color(mn_lab[i], s ? 1.0f : 0.78f, s ? 1.0f : 0.78f, s ? 1.0f : 0.78f, 1);
    set_color(mn_val[i], s ? 1.0f : 0.78f, s ? 1.0f : 0.78f, s ? 1.0f : 0.78f, 1);
}

static void mn_build(void) {
    mn_ngo = 0;
    if (!hud_alive || !hud_root) return;
    float X = mn_x(), Y = mn_y(), H = NMENU * MN_ROW + 100, P = 26;
    void *r = hud_root, *x;
#define C 0.5f, 0.5f
    mn_keep(img_at(r, C, X, Y, MN_W, H, 0, 0, 0, 0.86f));
    mn_keep(img_at(r, C, X, Y, MN_W, 1, 1, 1, 1, 0.14f));
    x = txt_at(r, C, X + P, Y + 18, 300, 18, 13, 3, 1, "SPEEDRUN MOD"); GREY(x); mn_keep(x);
    x = txt_at(r, C, X + MN_W - P - 300, Y + 18, 300, 18, 12, 5, 0, "INSERT  close"); GREY(x); mn_keep(x);
    float y = Y + 50;
    for (int i = 0; i < NMENU; i++, y += MN_ROW) {
        const MI *m = &MENU[i];
        mn_lab[i] = mn_val[i] = mn_bg[i] = 0;
        if (m->type == T_HDR) {
            x = txt_at(r, C, X + P, y + 6, 300, MN_ROW - 6, 11, 3, 1, m->label); GREY(x); mn_keep(x);
            continue;
        }
        mn_bg[i] = img_at(r, C, X + 12, y, MN_W - 24, MN_ROW, 1, 1, 1, 0); mn_keep(mn_bg[i]);
        mn_lab[i] = txt_at(r, C, X + P, y, 300, MN_ROW, 15, 3, 0, m->label); mn_keep(mn_lab[i]);
        mn_val[i] = txt_at(r, C, X + MN_W - P - 220, y, 220, MN_ROW, 15, 5, 1, ""); mn_keep(mn_val[i]);
    }
    x = txt_at(r, C, X + P, Y + H - 34, MN_W - 2 * P, 20, 12, 3, 0, "UP/DOWN  select     LEFT/RIGHT/ENTER  change     R  = applies after restart");
    GREY(x); mn_keep(x);
#undef C
    for (int i = 0; i < NMENU; i++) mn_paint_row(i);
    mn_built = 1;
}

static void mn_show(int on) {
    if (on && !mn_built) mn_build();
    if (!m_set_active) return;
    for (int i = 0; i < mn_ngo; i++) if (mn_go[i]) set_bool(m_set_active, mn_go[i], on);
    if (on) for (int i = 0; i < NMENU; i++) mn_paint_row(i);
}

static void menu_scene(void) { mn_built = 0; mn_open = 0; mn_ngo = 0; }

static void menu_frame(int f) {
    // клавиши: Insert, ↑ ↓ ← → Enter (с автоповтором при удержании)
    static const int vk[6] = {0x2D, 0x26, 0x28, 0x25, 0x27, 0x0D};
    int k = 0;
    if (f) for (int i = 0; i < 6; i++) if (GetAsyncKeyState(vk[i]) & 0x8000) k |= 1 << i;
    int press = k & ~mn_prev_keys;
    u64 now = GetTickCount64();
    if (press) mn_hold_t = now, mn_rep_t = now;
    else if ((k & 0x1E) && now - mn_hold_t > 350 && now - mn_rep_t > 70) { press = k & 0x1E; mn_rep_t = now; }
    mn_prev_keys = k;
    if (press & 1) { mn_open = !mn_open; mn_show(mn_open); }
    if (!mn_open || !(press & 0x3E)) return;
    int old = mn_sel;
    if (press & 2) do { mn_sel = (mn_sel - 1 + NMENU) % NMENU; } while (MENU[mn_sel].type == T_HDR);
    if (press & 4) do { mn_sel = (mn_sel + 1) % NMENU; } while (MENU[mn_sel].type == T_HDR);
    if (press & 8) mi_change(&MENU[mn_sel], -1);
    if (press & 0x30) mi_change(&MENU[mn_sel], +1);
    if (old != mn_sel) mn_paint_row(old);
    mn_paint_row(mn_sel);
}

static void menu_init(void *ga) {
    typedef void *(*t_ric)(const char *);
    t_ric ric = (t_ric)GetProcAddress(ga, "il2cpp_resolve_icall");
    if (ric) cam_reset_aspect = (t_reset_aspect)ric("UnityEngine.Camera::ResetAspect");
}
