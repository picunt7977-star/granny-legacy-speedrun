// Полностью автоматический подбор сидов (F9 внутри рана):
//  1) включает систему сидов, по очереди ставит версии 1.0 / 1.8 / 1.8+Extras и перезагружает сцену;
//  2) в каждой сцене замораживает время и сканирует активный SeedManager (scan.h);
//  3) возвращает твою версию/Extras, пишет в лог "AUTOSCAN done token=N";
//  4) bright-watch.py (Linux) видит это, гоняет eval.py и пишет best_seeds.ini со stamp=N;
//  5) мод берёт лучший сид для твоей версии, ставит GameSeed и перезапускает ран.

static const struct { int ver, extras; const char *tag; } AJ[] = {{0, 0, "1.0"}, {8, 0, "1.8"}, {8, 1, "1.8+Extras"}};
#define NAJ (int)(sizeof AJ / sizeof AJ[0])
static int au_stage, au_job, au_wait, au_token, au_shown = -1;
static int au_old_ver, au_old_extras;
static void *au_scene;
static u64 au_t0;
static char g_best[600];

static int best_key_seed(int ver, int extras) {
    char k[16];
    if (extras) wsprintfA(k, "extras"); else wsprintfA(k, "v%d", ver);
    return (int)GetPrivateProfileIntA("best", k, -1, g_best);
}

// применить лучший сид для текущих настроек (вызывается перед загрузкой сцены)
static void apply_best_seed(void) {
    if (!cfg("seeds", "auto_best", 0)) return;
    int s = best_key_seed(pref_get("CURVERSION", 8), pref_get("Extras", 0));
    if (s < 0) return;
    pref_set("FlashL", 1); pref_set("RandomSeed", 0); pref_set("GameSeed", s);
    char b[64]; wsprintfA(b, "best seed applied: %d", s); logs(b);
}

static int au_mask;  // какие версии сканировать: 1 = 1.0, 2 = 1.8, 4 = 1.8+Extras ([scan] jobs)
static int next_job(int j) { while (j < NAJ && !(au_mask >> j & 1)) j++; return j; }

static void auto_start(void) {
    if (au_stage || sc_running || !fn_restart || !m_setint) return;
    au_mask = cfg("scan", "jobs", 7);
    if (next_job(0) >= NAJ) { logs("AUTOSCAN: jobs=0, nothing to do"); return; }
    au_old_ver = pref_get("CURVERSION", 8);
    au_old_extras = pref_get("Extras", 0);
    au_job = next_job(0); au_stage = 1;
    logs("AUTOSCAN start");
}

// возвращает 1, если сцена перезагружается (дальше в этом кадре ничего не делать)
static int auto_tick(void *days) {
    switch (au_stage) {
    case 1: {  // загрузить сцену с нужной версией
        pref_set("FlashL", 1); pref_set("RandomSeed", 0);
        pref_set("CURVERSION", AJ[au_job].ver); pref_set("Extras", AJ[au_job].extras);
        char b[64]; wsprintfA(b, "AUTOSCAN job %d: %s", au_job + 1, AJ[au_job].tag); logs(b);
        au_scene = days; au_wait = 0; au_stage = 2;
        fn_restart(0, mi_restart);
        return 1;
    }
    case 2:  // ждём новую сцену и даём ей прогрузиться
        if (days == au_scene) return 0;
        if (set_ts) set_ts(0.0f);
        if (++au_wait < 20) return 0;
        scan_start();
        if (!sc_running) { logs("AUTOSCAN: scan failed, skip"); au_stage = 3; }
        else au_stage = 3;
        return 0;
    case 3:  // сканирование
        if (set_ts) set_ts(0.0f);
        if (sc_running) return 0;
        if ((au_job = next_job(au_job + 1)) < NAJ) { au_stage = 1; return 0; }
        pref_set("CURVERSION", au_old_ver); pref_set("Extras", au_old_extras);
        au_token = (int)(GetTickCount64() & 0x7fffffff);
        { char b[64]; wsprintfA(b, "AUTOSCAN done token=%d", au_token); logs(b); }
        au_t0 = GetTickCount64(); au_wait = 0; au_stage = 4;
        return 0;
    case 4: {  // ждём оценку от autobest.py (до 10 минут), файл проверяем раз в ~30 кадров
        if (set_ts) set_ts(0.0f);
        int late = GetTickCount64() - au_t0 >= 600000;
        if (++au_wait % 30 && !late) return 0;
        if ((int)GetPrivateProfileIntA("best", "stamp", -1, g_best) == au_token || late) {
            if (late) logs("AUTOSCAN: no eval result (timeout)");
            apply_best_seed();
            au_stage = 0;
            logs("AUTOSCAN finished");
            fn_restart(0, mi_restart);
            return 1;
        }
        return 0;
    }
    }
    return 0;
}

// отмена по R: закрыть файлы, вернуть настройки
static void auto_cancel(void) {
    if (!au_stage) return;
    if (sc_running) {
        for (int m = 0; m < sc_nmgr; m++) { sc_flush(m); CloseHandle(sc_file[m]); }
        sc_running = 0;
    }
    pref_set("CURVERSION", au_old_ver); pref_set("Extras", au_old_extras);
    au_stage = 0;
    logs("AUTOSCAN cancelled");
}

static void auto_hud(void) {
    if (!hud_alive || !au_stage) return;
    int key = au_stage * 1000000 + au_job * 100000 + sc_pos / 250;
    if (key == au_shown) return;
    char b[80];
    if (au_stage == 4) wsprintfA(b, "AUTO: evaluating routes...");
    else {
        int pct = scan_count ? (int)((long long)sc_pos * 1000 / scan_count) : 0;
        wsprintfA(b, "AUTO %s  %d / %d  (%d.%d%%)", AJ[au_job < NAJ ? au_job : NAJ - 1].tag, sc_pos, scan_count, pct / 10, pct % 10);
    }
    set_text(hud_hint, b);
    hud_hint_locked = 1;
    au_shown = key;
}
