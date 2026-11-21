// Статистика попыток и ресетов (speedrun.ini [stats]).
//  * попытка = ран, в котором таймер стартовал (встал с кровати); конец — R, перезагрузка сцены или побег
//  * stats.ini: по категории (версия + extras + сложность) — попытки, финиши, ресеты,
//    сколько раз дошёл до каждого предмета и после какого предмета чаще всего ресет
//  * attempts.txt: строка на каждую попытку (дата, номер, как закончилась, время, сплиты)
//  * пока лежишь в кровати — карточка статистики слева сверху (там, где во время рана сплиты)
// Подключается в speedrun.c после extras.h.

__declspec(dllimport) u32 WINAPI GetPrivateProfileStringA(const char *, const char *, const char *, char *, u32, const char *);

static char g_stats[600], g_att[600];
static int st_open;           // попытка идёт и ещё не записана
static void *st_go[40];       // объекты карточки (прячем, когда ран начался)
static int st_ngo, st_shown;

static void stats_paths(void) {
    g_stats[0] = 0; scat(g_stats, g_dir); scat(g_stats, "stats.ini");
    g_att[0] = 0; scat(g_att, g_dir); scat(g_att, "attempts.txt");
}
static void stats_cat(char *sec) {  // секция категории: "v1.8_Normal", "v1.0_extras_Hard"
    int ver = pref_get("CURVERSION", 8), ext = pref_get("Extras", 0), diff = pref_get("Diff", 0);
    wsprintfA(sec, "v1.%d%s_%s", ver, ext ? "_extras" : "", diff_name(diff));
}
static int st_get(const char *sec, const char *key) { return (int)GetPrivateProfileIntA(sec, key, 0, g_stats); }
static void st_add(const char *sec, const char *key, int d) {
    char v[16]; wsprintfA(v, "%d", st_get(sec, key) + d);
    WritePrivateProfileStringA(sec, key, v, g_stats);
}

static void stats_begin(void) {
    if (!cfg("stats", "enabled", 1)) return;
    st_open = 1;
}

// how: 0 — ресет (R), 1 — сцена перезагрузилась иначе (меню/выход), 2 — побег
static void stats_end(int how) {
    if (!st_open) return;
    st_open = 0;
    if (!g_stats[0]) stats_paths();
    int ms = how == 2 && run_final_ms >= 0 ? run_final_ms : cur_run_ms();
    char sec[64], key[80];
    stats_cat(sec);
    st_add(sec, "attempts", 1);
    st_add(sec, how == 2 ? "finished" : "resets", 1);
    for (int i = 0; i < nspl; i++) { wsprintfA(key, "reach.%s", spl[i].name); st_add(sec, key, 1); }
    if (how != 2) {
        wsprintfA(key, "reset_after.%s", nspl ? spl[nspl - 1].name : "start");
        st_add(sec, key, 1);
        st_add(sec, "reset_ms_sum", ms);
    }
    // строка в attempts.txt
    SYSTIME st; GetLocalTime(&st);
    char t[32], line[700];
    fmt_time(t, (u64)(ms < 0 ? 0 : ms));
    static const char *HOW[3] = {"reset ", "menu  ", "FINISH"};
    wsprintfA(line, "%02u.%02u.%u %02u:%02u  %s  #%d  %s  %s", st.d, st.mo, st.y, st.h, st.mi, sec, st_get(sec, "attempts"), HOW[how], t);
    for (int i = 0; i < nspl; i++) {
        char s2[32], e[64]; fmt_time(s2, spl[i].ms);
        wsprintfA(e, "%s %s %s", i ? "," : "  |", s2, spl[i].name); scat(line, e);
    }
    scat(line, "\r\n");
    HANDLE f = CreateFileA(g_att, 4 /*FILE_APPEND_DATA*/, 1, 0, 4 /*OPEN_ALWAYS*/, 0x80, 0);
    if (f != (HANDLE)-1) { u32 n = 0, w; while (line[n]) n++; WriteFile(f, line, n, &w, 0); CloseHandle(f); }
    char lb[120]; wsprintfA(lb, "stats: %s %s %s", sec, HOW[how], t); logs(lb);
}

// ---------- карточка статистики (пока в кровати) ----------
static void st_keep(void *comp) { if (comp && st_ngo < 40) st_go[st_ngo++] = inv(m_comp_go, comp, 0); }
static int pct(int a, int b) { return b > 0 ? (a * 100 + b / 2) / b : 0; }

static void stats_scene(void) {
    st_ngo = 0; st_shown = 0;
    if (!cfg("stats", "enabled", 1) || !cfg("stats", "panel", 1) || !hud_alive || !hud_root) return;
    if (!g_stats[0]) stats_paths();
    char sec[64], b[160];
    stats_cat(sec);
    int att = st_get(sec, "attempts"), fin = st_get(sec, "finished"), res = st_get(sec, "resets");
    // предметы: все ключи reach.* секции → топ по числу
    static char keys[4096];
    struct { char name[40]; int n; } it[24];
    int nit = 0;
    struct { char name[40]; int n; } ra[24];
    int nra = 0;
    GetPrivateProfileStringA(sec, 0, "", keys, sizeof keys, g_stats);
    for (char *k = keys; *k; ) {
        int L = 0; while (k[L]) L++;
        if (L > 6 && k[0] == 'r' && k[1] == 'e' && k[2] == 'a' && k[3] == 'c' && k[4] == 'h' && k[5] == '.' && nit < 24) {
            int j = 0; for (; k[6 + j] && j < 39; j++) it[nit].name[j] = k[6 + j];
            it[nit].name[j] = 0; it[nit].n = st_get(sec, k); nit++;
        }
        if (L > 12 && k[0] == 'r' && k[5] == '_' && k[6] == 'a' && k[11] == '.' && nra < 24) {  // reset_after.*
            int j = 0; for (; k[12 + j] && j < 39; j++) ra[nra].name[j] = k[12 + j];
            ra[nra].name[j] = 0; ra[nra].n = st_get(sec, k); nra++;
        }
        k += L + 1;
    }
    for (int i = 0; i < nit; i++) for (int j = i + 1; j < nit; j++)
        if (it[j].n > it[i].n) { char tn[40]; int tv = it[i].n; for (int c = 0; c < 40; c++) tn[c] = it[i].name[c];
            for (int c = 0; c < 40; c++) it[i].name[c] = it[j].name[c]; it[i].n = it[j].n;
            for (int c = 0; c < 40; c++) it[j].name[c] = tn[c]; it[j].n = tv; }
    int worst = -1;
    for (int i = 0; i < nra; i++) if (worst < 0 || ra[i].n > ra[worst].n) worst = i;

    int rows = nit < 8 ? nit : 8;
    float X = SPL_X, Y = SPL_Y, W = SPL_W + 40, H = 30 + 22 * 2 + (rows ? 8 + rows * SPL_ROW : 0) + (worst >= 0 ? 30 : 0) + 10;
    void *r = hud_root, *x;
    st_keep(img_at(r, 0, 1, X, Y, W, H, 0, 0, 0, 0.62f));
    st_keep(img_at(r, 0, 1, X, Y, W, 1, 1, 1, 1, 0.10f));
    wsprintfA(b, "STATS  %s", sec);
    x = txt_at(r, 0, 1, X + 14, Y + 8, W - 28, 16, 11, 3, 1, b); GREY(x); st_keep(x);
    wsprintfA(b, "attempts %d    finished %d (%d%%)", att, fin, pct(fin, att));
    st_keep(txt_at(r, 0, 1, X + 14, Y + 30, W - 28, 22, 15, 3, 0, b));
    if (res) {
        int avg = st_get(sec, "reset_ms_sum") / res;
        char t[32]; fmt_time(t, (u64)avg);
        wsprintfA(b, "resets %d    avg reset at %s", res, t);
    } else wsprintfA(b, "no resets yet");
    x = txt_at(r, 0, 1, X + 14, Y + 52, W - 28, 22, 13, 3, 0, b); GREY(x); st_keep(x);
    float y = Y + 82;
    for (int i = 0; i < rows; i++, y += SPL_ROW) {
        wsprintfA(b, "%d%%", pct(it[i].n, att));
        st_keep(txt_at(r, 0, 1, X + 14, y, 52, SPL_ROW, 15, 5 /*MiddleRight*/, 1, b));
        st_keep(txt_at(r, 0, 1, X + 80, y, W - 94, SPL_ROW, 15, 3, 0, it[i].name));
    }
    if (worst >= 0) {
        wsprintfA(b, "most resets after: %s (%d%%)", ra[worst].name, pct(ra[worst].n, res));
        x = txt_at(r, 0, 1, X + 14, y + 6, W - 28, 20, 13, 3, 0, b); GREY(x); st_keep(x);
    }
    st_shown = 1;
}

static void stats_frame(void) {  // ран начался — карточку прячем (её место занимают сплиты)
    if (!st_shown || t_state == 0 || !m_set_active) return;
    for (int i = 0; i < st_ngo; i++) if (st_go[i]) set_bool(m_set_active, st_go[i], 0);
    st_shown = 0;
}
