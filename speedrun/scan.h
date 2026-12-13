// Сканер сидов: прогоняет родной SeedManager.GeneratePlacement() по диапазону сидов
// и пишет координаты предметов в файл seeds_<менеджер>.txt рядом с игрой.
// Запуск — клавиша F9 внутри рана; сканируется активный SeedManager (текущая версия/Extras).
// После сканирования раскладка в сцене сбита — нажать R (рестарт).

static void *c_SeedMgr, *c_PPrefs, *c_Obj, *c_Comp;
static const void *m_gen, *m_findall, *m_getname, *m_setint, *m_getint, *m_comp_go, *m_active_h, *m_active_s, *m_getpos;
static void *ty_SeedMgr;
static int scan_key, scan_from, scan_count, scan_per_frame;

static int sc_running, sc_pos, sc_nmgr;
static void *sc_mgr[4];
static char sc_name[4][64];
static int sc_old_random, sc_old_seed;
static u64 sc_t0;
static HANDLE sc_file[4];
static char sc_buf[4][1 << 16];
static int sc_len[4];

static void sc_flush(int i) {
    if (sc_len[i] && sc_file[i] != (HANDLE)-1) { u32 w; WriteFile(sc_file[i], sc_buf[i], sc_len[i], &w, 0); }
    sc_len[i] = 0;
}
static void sc_put(int i, const char *s) {
    int n = 0; while (s[n]) n++;
    if (sc_len[i] + n > (int)sizeof sc_buf[i]) sc_flush(i);
    for (int k = 0; k < n; k++) sc_buf[i][sc_len[i]++] = s[k];
}

static void scan_api_init(void *dom, t_asm_open ao, t_asm_img ai, void *img) {
    c_SeedMgr = h_cls(img, "", "SeedManager");
    c_PPrefs = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "PlayerPrefs");
    c_Obj = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Object");
    c_Comp = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Component");
    void *c_Res = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Resources");
    void *c_Tr = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Transform");
    if (!c_SeedMgr || !c_PPrefs || !c_Obj || !c_Comp || !c_Res || !c_Tr) { logs("SCAN: classes missing"); return; }
    ty_SeedMgr = h_type_obj(h_class_type(c_SeedMgr));
    m_gen = h_meth(c_SeedMgr, "GeneratePlacement", 0);
    m_findall = h_meth(c_Obj, "FindObjectsOfType", 2);  // (Type, includeInactive); FindObjectsOfTypeAll вырезан
    m_getname = h_meth(c_Obj, "get_name", 0);
    m_setint = h_meth(c_PPrefs, "SetInt", 2);
    m_getint = h_meth(c_PPrefs, "GetInt", 2);
    m_comp_go = h_meth(c_Comp, "get_gameObject", 0);
    m_active_h = h_meth(c_GameObject, "get_activeInHierarchy", 0);
    m_active_s = h_meth(c_GameObject, "get_activeSelf", 0);
    m_getpos = h_meth(c_Tr, "get_position", 0);
    char b[160];
    wsprintfA(b, "SCAN api: gen=%d findall=%d name=%d prefs=%d/%d pos=%d", m_gen != 0, m_findall != 0, m_getname != 0,
              m_setint != 0, m_getint != 0, m_getpos != 0);
    logs(b);
}

static void str_to_ascii(void *s, char *out, int max) {
    int n = 0;
    if (s) {
        int len = *(int *)((char *)s + 0x10);
        unsigned short *c = (unsigned short *)((char *)s + 0x14);
        for (int i = 0; i < len && n < max - 1; i++) out[n++] = c[i] < 128 ? (char)c[i] : '?';
    }
    out[n] = 0;
}
static void pref_set(const char *k, int v) { void *a[2] = {h_str(k), &v}; inv(m_setint, 0, a); }
static int pref_get(const char *k, int def) { void *a[2] = {h_str(k), &def}; void *r = inv(m_getint, 0, a); return r ? *(int *)((char *)r + 0x10) : def; }
static int obj_bool(const void *m, void *o) { void *r = inv(m, o, 0); return r ? *(unsigned char *)((char *)r + 0x10) : 0; }

static void scan_start(void) {
    if (sc_running || !m_gen || !m_findall) return;
    unsigned char inactive = 0;
    void *a[2] = {ty_SeedMgr, &inactive};
    void *arr = inv(m_findall, 0, a);
    if (!arr) { logs("SCAN: FindObjectsOfType failed"); return; }
    u64 n = *(u64 *)((char *)arr + 0x18);
    void **items = (void **)((char *)arr + 0x20);
    sc_nmgr = 0;
    for (u64 i = 0; i < n && sc_nmgr < 4; i++) {
        void *sm = items[i];
        void *go = inv(m_comp_go, sm, 0);
        if (!go || !obj_bool(m_active_h, go)) continue;  // только активный (текущая версия)
        str_to_ascii(inv(m_getname, sm, 0), sc_name[sc_nmgr], 64);
        sc_mgr[sc_nmgr++] = gc_scene_keep(sm);
    }
    if (!sc_nmgr) { logs("SCAN: no active SeedManager (seed system off? toggle in menu)"); return; }

    sc_old_random = pref_get("RandomSeed", 0);
    sc_old_seed = pref_get("GameSeed", 0);
    pref_set("RandomSeed", 0);

    for (int m = 0; m < sc_nmgr; m++) {
        char path[700]; path[0] = 0;
        scat(path, g_dir); scat(path, "seeds_"); scat(path, sc_name[m]); scat(path, ".txt");
        sc_file[m] = CreateFileA(path, 0x40000000 /*GENERIC_WRITE*/, 1, 0, 2 /*CREATE_ALWAYS*/, 0x80, 0);
        sc_len[m] = 0;
        // заголовок: имена предметов
        void *list = *(void **)((char *)sc_mgr[m] + 0x20);
        int cnt = list ? *(int *)((char *)list + 0x18) : 0;
        void *arr2 = list ? *(void **)((char *)list + 0x10) : 0;
        sc_put(m, "#items");
        for (int k = 0; k < cnt; k++) {
            void *go = ((void **)((char *)arr2 + 0x20))[k];
            char nm[64]; str_to_ascii(go ? inv(m_getname, go, 0) : 0, nm, 64);
            for (char *p = nm; *p; p++) if (*p == ' ') *p = '_';
            sc_put(m, " "); sc_put(m, nm);
        }
        sc_put(m, "\n");
        char b[160]; wsprintfA(b, "SCAN start: %s items=%d seeds %d..%d", sc_name[m], cnt, scan_from, scan_from + scan_count - 1); logs(b);
    }
    sc_pos = 0; sc_running = 1; sc_t0 = GetTickCount64();
}

static void scan_one(int seed) {
    pref_set("GameSeed", seed);
    for (int m = 0; m < sc_nmgr; m++) {
        inv(m_gen, sc_mgr[m], 0);
        void *list = *(void **)((char *)sc_mgr[m] + 0x20);
        int cnt = list ? *(int *)((char *)list + 0x18) : 0;
        void *arr = list ? *(void **)((char *)list + 0x10) : 0;
        char b[64];
        wsprintfA(b, "%d", seed); sc_put(m, b);
        for (int k = 0; k < cnt; k++) {
            void *go = ((void **)((char *)arr + 0x20))[k];
            int x = 0, y = 0, z = 0, act = 0;
            if (go) {
                void *box = inv(m_getpos, tr_of(go), 0);
                if (box) {
                    float *v = (float *)((char *)box + 0x10);
                    x = (int)(v[0] * 100.0f); y = (int)(v[1] * 100.0f); z = (int)(v[2] * 100.0f);
                }
                act = obj_bool(m_active_s, go);
            }
            wsprintfA(b, " %d,%d,%d,%d", x, y, z, act); sc_put(m, b);
        }
        sc_put(m, "\n");
    }
}

static void scan_tick(void) {
    if (!sc_running) return;
    for (int i = 0; i < scan_per_frame && sc_pos < scan_count; i++, sc_pos++) scan_one(scan_from + sc_pos);
    if (sc_pos % 50000 < scan_per_frame || sc_pos >= scan_count) {
        char b[96]; wsprintfA(b, "SCAN %d/%d (%u s)", sc_pos, scan_count, (u32)((GetTickCount64() - sc_t0) / 1000)); logs(b);
    }
    if (sc_pos >= scan_count) {
        for (int m = 0; m < sc_nmgr; m++) { sc_flush(m); CloseHandle(sc_file[m]); }
        pref_set("RandomSeed", sc_old_random);
        pref_set("GameSeed", sc_old_seed);
        sc_running = 0;
        logs("SCAN done - press R");
    }
}
