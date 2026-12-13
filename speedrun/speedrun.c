// Granny: Legacy — спидран-мод (прокси version.dll, без CRT)
//  * пропуск подъёма с кровати: ускорение времени, пока идёт корутина Days.StartDays
//  * рестарт рана по клавише: Paused.RestartP() (перезагрузка сцены с тем же сидом)
//  * HUD в игре (Unity UI): таймер рана (старт — встал с кровати, стоп — побег), клавиши и мышь
// Настройки — speedrun.ini рядом с игрой.

typedef unsigned long long u64;
typedef unsigned int u32;
typedef unsigned short u16;
typedef int BOOL;
typedef void *HANDLE;
#define WINAPI __stdcall

__declspec(dllimport) void *WINAPI LoadLibraryA(const char *);
__declspec(dllimport) void *WINAPI GetProcAddress(void *, const char *);
__declspec(dllimport) void *WINAPI GetModuleHandleA(const char *);
__declspec(dllimport) HANDLE WINAPI CreateThread(void *, u64, u32 (WINAPI *)(void *), void *, u32, u32 *);
__declspec(dllimport) void WINAPI Sleep(u32);
__declspec(dllimport) u32 WINAPI GetCurrentProcessId(void);
__declspec(dllimport) BOOL WINAPI VirtualProtect(void *, u64, u32, u32 *);
__declspec(dllimport) u32 WINAPI GetPrivateProfileIntA(const char *, const char *, int, const char *);
__declspec(dllimport) u32 WINAPI GetModuleFileNameA(void *, char *, u32);
__declspec(dllimport) HANDLE WINAPI CreateFileA(const char *, u32, u32, void *, u32, u32, HANDLE);
__declspec(dllimport) BOOL WINAPI WriteFile(HANDLE, const void *, u32, u32 *, void *);
__declspec(dllimport) BOOL WINAPI CloseHandle(HANDLE);
__declspec(dllimport) u64 WINAPI GetTickCount64(void);
__declspec(dllimport) u32 WINAPI GetSystemDirectoryA(char *, u32);
__declspec(dllimport) short WINAPI GetAsyncKeyState(int);
__declspec(dllimport) void *WINAPI GetForegroundWindow(void);
__declspec(dllimport) u32 WINAPI GetWindowThreadProcessId(void *, u32 *);
__declspec(dllimport) int __cdecl wsprintfA(char *, const char *, ...);

int _fltused = 0;  // нужен MSVC-ABI при работе с float без CRT

// ---------- прокси version.dll: переходы на настоящую из system32 ----------
void *p_real[17];
static const char *real_names[17] = {
    "GetFileVersionInfoA", "GetFileVersionInfoByHandle", "GetFileVersionInfoExA", "GetFileVersionInfoExW",
    "GetFileVersionInfoSizeA", "GetFileVersionInfoSizeExA", "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW",
    "GetFileVersionInfoW", "VerFindFileA", "VerFindFileW", "VerInstallFileA", "VerInstallFileW",
    "VerLanguageNameA", "VerLanguageNameW", "VerQueryValueA", "VerQueryValueW"};
#define STUB(n, i) __asm__(".globl " #n "\n" #n ":\n jmpq *p_real+" #i "*8(%rip)\n");
STUB(GetFileVersionInfoA, 0) STUB(GetFileVersionInfoByHandle, 1) STUB(GetFileVersionInfoExA, 2)
STUB(GetFileVersionInfoExW, 3) STUB(GetFileVersionInfoSizeA, 4) STUB(GetFileVersionInfoSizeExA, 5)
STUB(GetFileVersionInfoSizeExW, 6) STUB(GetFileVersionInfoSizeW, 7) STUB(GetFileVersionInfoW, 8)
STUB(VerFindFileA, 9) STUB(VerFindFileW, 10) STUB(VerInstallFileA, 11) STUB(VerInstallFileW, 12)
STUB(VerLanguageNameA, 13) STUB(VerLanguageNameW, 14) STUB(VerQueryValueA, 15) STUB(VerQueryValueW, 16)

// ---------- лог и настройки ----------
static char g_dir[512], g_ini[600], g_log[600];
static void logs(const char *s) {
    HANDLE h = CreateFileA(g_log, 4 /*FILE_APPEND_DATA*/, 1, 0, 4 /*OPEN_ALWAYS*/, 0x80, 0);
    if (h == (HANDLE)-1) return;
    u32 n = 0, w; while (s[n]) n++;
    WriteFile(h, s, n, &w, 0); WriteFile(h, "\r\n", 2, &w, 0); CloseHandle(h);
}
static int cfg(const char *sec, const char *key, int def) { return (int)GetPrivateProfileIntA(sec, key, def, g_ini); }
static int streq(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static void scat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)); }

// ---------- il2cpp ----------
typedef void *(*t_domain_get)(void);
typedef void *(*t_thread_attach)(void *);
typedef void *(*t_assembly_open)(void *, const char *);
typedef void *(*t_assembly_image)(void *);
typedef void *(*t_class_from_name)(void *, const char *, const char *);
typedef void *(*t_method_from_name)(void *, const char *, int);
typedef void *(*t_nested)(void *, void **);
typedef const char *(*t_class_name)(void *);
typedef void *(*t_icall)(const char *);
typedef void *(*t_string_new)(const char *);
typedef u32 (*t_gchandle_new)(void *, int);

typedef void (*t_update)(void *, const void *);
typedef unsigned char (*t_movenext)(void *, const void *);
typedef void (*t_restart)(void *, const void *);
typedef void (*t_set_ts)(float);
typedef float (*t_get_ts)(void);
typedef float (*t_get_dt)(void);
typedef float (*t_get_axis)(void *);

static t_update orig_update;
static t_movenext orig_movenext;
static t_restart fn_restart;
static const void *mi_restart;
static t_set_ts set_ts;
static t_get_ts get_ts;
static t_get_dt get_dt;
static const void *m_get_axis;        // Input.GetAxis(string) через runtime_invoke
static void *s_mouse_x, *s_mouse_y;   // строки "Mouse X"/"Mouse Y" (закреплены от GC)

static void *last_days;          // экземпляр Days: сменился = новая сцена (новый ран)
static int movenext_seen;        // перехват корутины реально срабатывает
static float wake_timer;         // запасной таймер подъёма (игровые секунды)
#define WAKE_LEN 17.6f           // 2 + 3 + 2 + 10.5 с — подъём в первый день

static int k_restart, k_skip, auto_skip, speed;
static volatile int wake_running, skipping, skipped_this_wake;
static int prev_restart, prev_skip;

// таймер рана: 0 — ждём подъёма, 1 — идёт, 2 — побег (остановлен)
static int t_state, attempts,pace_started,pace_finished;
static u64 frame_now;
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(u64 *);
__declspec(dllimport) BOOL WINAPI QueryPerformanceFrequency(u64 *);
static u64 perf_freq,perf_last,perf_max,perf_sum;
static u32 perf_n,perf_slow;
static void perf_sample(int valid){
    if(!valid || !perf_freq){perf_last=0;return;}
    u64 t;
    if(!QueryPerformanceCounter(&t))return;
    if(perf_last && t>perf_last){
        u64 dt=t-perf_last;
        perf_sum+=dt;perf_n++;
        if(dt>perf_max)perf_max=dt;
        if(dt*700>perf_freq)perf_slow++;
    }
    perf_last=t;
}
static void perf_report(void){
    if(perf_n && perf_sum){
        char b[160];
        u32 worst=(u32)(perf_max*1000*1000/perf_freq);
        wsprintfA(b,"perf: avg=%u fps, worst=%u.%03u ms, below 700=%u/%u frames",
            (u32)(perf_freq*perf_n/perf_sum),worst/1000,worst%1000,perf_slow,perf_n);
        logs(b);
    }
    perf_last=perf_max=perf_sum=perf_n=perf_slow=0;
}
static u64 t_start, t_end;
static int run_final_ms = -1;      // итоговое время рана (с таймера игры), -1 — нет
static int (*run_ms_src)(void);     // текущее время рана с таймера игры (extras.h), -1 — недоступно

// клавиши для показа (порядок = биты, оверлей знает этот порядок)
static const int show_vk[] = {'W', 'A', 'S', 'D', 0x10 /*Shift*/, 'C', 0x20 /*Space*/, 'E', 'F', 0x01 /*ЛКМ*/, 0x02 /*ПКМ*/, 0x04 /*колесо*/};
#define NKEYS (int)(sizeof show_vk / sizeof show_vk[0])

static int focused(void) {
    u32 pid = 0;
    void *w = GetForegroundWindow();
    if (!w) return 0;
    GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}

static void stop_skip(void) {
    if (skipping) { skipping = 0; if (set_ts && get_ts && get_ts() > 1.0f) set_ts(1.0f); }
}

static void capture_run_settings(void);
static void stats_begin(void);
static void timer_start(void) {
    if (t_state != 0) return;
    t_state = 1; t_start = GetTickCount64(); logs("timer start");
    capture_run_settings();
    pace_started++;
    stats_begin();
}
static void timer_reset(void) { t_state = 0; t_start = t_end = 0; run_final_ms = -1; }

#include "hud.h"
#include "scan.h"
#include "auto.h"
static int cm_mode;
static void *swap_method(void *, void *, const char *);
static void custom_modes_prepare_restart(void);
#include "extras.h"
#include "custom-modes.h"
#include "stats.h"
#include "floor-glow.h"
#include "menu.h"
static int prev_scan;

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// Days.Update — каждый кадр на главном потоке
static void hk_update(void *self, const void *mi) {
    frame_now=GetTickCount64();
    int f = focused();
    perf_sample(f && self==last_days && t_state==1 && !sc_running && !au_stage && !mn_open);
    int dr = f && (GetAsyncKeyState(k_restart) & 0x8000);
    int ds = f && (GetAsyncKeyState(k_skip) & 0x8000);
    int pr = dr && !prev_restart, ps = ds && !prev_skip;
    prev_restart = dr; prev_skip = ds;

    if (self != last_days) {  // новая сцена — начался подъём с кровати
        perf_report();
        stats_end(1);
        skin_clear();
        gc_scene_reset();
        gc_scene_keep(self);  // Days не должен переиспользоваться GC до следующей сцены
        last_days = self; wake_timer = 0.0f; skipped_this_wake = 0;
        if (!movenext_seen) wake_running = 1;
        timer_reset();
        logs("wake start");
        if (!sc_running) { sc_pos = 0; hud_hint_locked = 0; }
        au_shown = -1;
        hud_create();
        if (!au_stage) attempts++;
        custom_modes_scene();
        extras_scene();
        floor_glow_scene();
        stats_scene();
        menu_scene();
        frame_now=GetTickCount64();
    }
    if (!movenext_seen && wake_running && get_dt) {  // запасной вариант без перехвата корутины
        wake_timer += get_dt();
        if (wake_timer >= WAKE_LEN) { wake_running = 0; stop_skip(); logs("wake-up done (timer)"); timer_start(); }
    }

    if (pr && fn_restart) {
        perf_report();
        logs("restart");
        skipping = 0; skipped_this_wake = 0; wake_running = 0;
        stats_end(0);
        timer_reset();
        auto_cancel();
        apply_best_seed();
        custom_modes_prepare_restart();
        fn_restart(0, mi_restart);  // Time.timeScale=1, LoadScene("Scene")
        return;                     // сцена перезагрузится, старый Update дальше не нужен
    }
    if (wake_running && !skipping && (ps || (auto_skip && !skipped_this_wake))) {
        skipping = 1; skipped_this_wake = 1;
        logs("skip wake-up");
    }
    if (skipping && set_ts && get_ts) {
        float cur = get_ts();
        if (cur != 0.0f && cur != (float)speed) set_ts((float)speed);  // 0 = пауза, не трогаем
    }

    // автоподбор сидов (F9): все версии → оценка → лучший сид
    int dsc = f && (GetAsyncKeyState(scan_key) & 0x8000);
    if (dsc && !prev_scan) auto_start();
    prev_scan = dsc;
    scan_tick();
    if (au_stage) {
        if (auto_tick(self)) return;
        auto_hud();
    } else if (hud_alive && sc_pos) {
        static int shown = -1;
        if (sc_pos != shown) { set_text(hud_hint, "SEEDS: done"); shown = sc_pos; hud_hint_locked = 1; }
    }

    // клавиши и мышь для HUD
    int keys = 0, mdx = 0, mdy = 0;
    if (f && hud_alive && inp_mode) {
        for (int i = 0; i < NKEYS; i++) if (key_bg[i] && (show_vk[i]==k_skip ? ds : show_vk[i]==k_restart ? dr : (GetAsyncKeyState(show_vk[i]) & 0x8000))) keys |= 1 << i;
        if (dot_rt && m_get_axis && s_mouse_x && s_mouse_y) {
            void *ax[1] = {s_mouse_x}, *ay[1] = {s_mouse_y};
            void *rx = inv(m_get_axis, 0, ax), *ry = inv(m_get_axis, 0, ay);
            if (rx) mdx = clampi((int)(*(float *)((char *)rx + 0x10) * 100.0f), -2000, 2000);
            if (ry) mdy = clampi((int)(*(float *)((char *)ry + 0x10) * 100.0f), -2000, 2000);
        }
    }
    hud_update(keys, mdx, mdy);
    custom_modes_frame();
    extras_frame(f);
    floor_glow_frame();
    stats_frame();
    menu_frame(f);

    orig_update(self, mi);
}

// Days.<StartDays>d__140.MoveNext — корутина подъёма
static unsigned char hk_movenext(void *self, const void *mi) {
    if (!movenext_seen) { movenext_seen = 1; logs("coroutine hook works"); }
    if (!wake_running) { wake_running = 1; skipped_this_wake = 0; }
    unsigned char r = orig_movenext(self, mi);
    if (!r) { wake_running = 0; stop_skip(); logs("wake-up done"); timer_start(); }
    return r;
}

// Escapes.<WaitDoor/WaitCar/WaitCellar/WaitRobo>.MoveNext — побег, стоп таймера
static t_movenext orig_esc[4];
static void escape_hit(int i) {
    if (t_state == 1) {
        t_state = 2; t_end = GetTickCount64(); perf_report();
        char b[64]; wsprintfA(b, "escape %d: %u ms", i, (u32)(t_end - t_start)); logs(b);
        run_complete(i);
        stats_end(2);
    }
}
#define ESC_HOOK(i) static unsigned char hk_esc##i(void *s, const void *m) { escape_hit(i); return orig_esc[i](s, m); }
ESC_HOOK(0) ESC_HOOK(1) ESC_HOOK(2) ESC_HOOK(3)
static void *esc_hooks[4] = {(void *)hk_esc0, (void *)hk_esc1, (void *)hk_esc2, (void *)hk_esc3};
static const char *esc_names[4] = {"<WaitDoor>d__65", "<WaitCar>d__64", "<WaitCellar>d__61", "<WaitRobo>d__62"};

static int g_vt_patched;
// подмена указателей в MethodInfo (methodPointer и virtualMethodPointer)
// + в vtable класса (пары {methodPtr, MethodInfo*}) — через неё Unity зовёт MoveNext корутин
static void *swap_method(void *mi, void *hook, const char *expect) {
    void **m = (void **)mi;
    if (!m || !streq((const char *)m[3], expect)) return 0;  // m[3] = name — проверка раскладки
    void *orig = m[0];
    u32 old;
    VirtualProtect(m, 16, 0x04, &old);
    m[0] = hook; m[1] = hook;
    VirtualProtect(m, 16, old, &old);
    void **k = (void **)m[4];  // m[4] = klass
    for (int i = 0; k && i < 0x300 / 8; i++) {
        if (k[i] == orig && k[i + 1] == mi) {
            VirtualProtect(&k[i], 8, 0x04, &old); k[i] = hook; VirtualProtect(&k[i], 8, old, &old);
            g_vt_patched++;
        }
    }
    return orig;
}

static t_nested p_nested;
static t_class_name p_class_name;
static void *find_nested(void *klass, const char *name) {
    void *it = 0, *k;
    while ((k = p_nested(klass, &it))) if (streq(p_class_name(k), name)) return k;
    return 0;
}

static u32 WINAPI init_thread(void *arg) {
    (void)arg;
    void *ga;
    while (!(ga = GetModuleHandleA("GameAssembly.dll"))) Sleep(50);
    Sleep(1500);  // даём il2cpp инициализироваться
#define IMP(t, n) t n = (t)GetProcAddress(ga, #n)
    IMP(t_domain_get, il2cpp_domain_get);
    IMP(t_thread_attach, il2cpp_thread_attach);
    IMP(t_assembly_open, il2cpp_domain_assembly_open);
    IMP(t_assembly_image, il2cpp_assembly_get_image);
    IMP(t_class_from_name, il2cpp_class_from_name);
    IMP(t_method_from_name, il2cpp_class_get_method_from_name);
    IMP(t_icall, il2cpp_resolve_icall);
    IMP(t_string_new, il2cpp_string_new);
    IMP(t_gchandle_new, il2cpp_gchandle_new);
    p_nested = (t_nested)GetProcAddress(ga, "il2cpp_class_get_nested_types");
    p_class_name = (t_class_name)GetProcAddress(ga, "il2cpp_class_get_name");

    void *dom = 0, *asmb = 0;
    for (int i = 0; i < 400 && !asmb; i++) {
        dom = il2cpp_domain_get();
        if (dom) asmb = il2cpp_domain_assembly_open(dom, "Assembly-CSharp");
        if (!asmb) Sleep(100);
    }
    if (!asmb) { logs("ERR: Assembly-CSharp not found"); return 0; }
    il2cpp_thread_attach(dom);
    QueryPerformanceFrequency(&perf_freq);
    hud_api_init(ga, dom);
    skin_init(ga,dom);
    extras_init(ga);
    menu_init(ga);
    void *img = il2cpp_assembly_get_image(asmb);
    scan_api_init(dom, (t_asm_open)il2cpp_domain_assembly_open, (t_asm_img)il2cpp_assembly_get_image, img);
    floor_glow_init(ga, dom, img);
    custom_modes_init(ga, dom, img);
    void *cDays = il2cpp_class_from_name(img, "", "Days");
    void *cPaused = il2cpp_class_from_name(img, "", "Paused");
    void *cEsc = il2cpp_class_from_name(img, "", "Escapes");
    if (!cDays || !cPaused) { logs("ERR: classes"); return 0; }

    set_ts = (t_set_ts)il2cpp_resolve_icall("UnityEngine.Time::set_timeScale");
    get_ts = (t_get_ts)il2cpp_resolve_icall("UnityEngine.Time::get_timeScale");
    get_dt = (t_get_dt)il2cpp_resolve_icall("UnityEngine.Time::get_deltaTime");
    {
        void *cIn = find_cls(dom, (t_asm_open)il2cpp_domain_assembly_open, (t_asm_img)il2cpp_assembly_get_image,
                             "UnityEngine.InputLegacyModule", "UnityEngine", "Input");
        m_get_axis = cIn ? h_meth(cIn, "GetAxis", 1) : 0;
    }
    if (!set_ts || !get_ts) logs("WARN: timeScale icalls not found");
    if (m_get_axis && il2cpp_string_new && il2cpp_gchandle_new) {
        s_mouse_x = il2cpp_string_new("Mouse X"); il2cpp_gchandle_new(s_mouse_x, 1);
        s_mouse_y = il2cpp_string_new("Mouse Y"); il2cpp_gchandle_new(s_mouse_y, 1);
    }

    mi_restart = il2cpp_class_get_method_from_name(cPaused, "RestartP", 0);
    if (mi_restart) fn_restart = (t_restart)((void **)mi_restart)[0];

    void *cSD = find_nested(cDays, "<StartDays>d__140");
    if (cSD) orig_movenext = (t_movenext)swap_method(il2cpp_class_get_method_from_name(cSD, "MoveNext", 0), (void *)hk_movenext, "MoveNext");
    int nesc = 0;
    for (int i = 0; cEsc && i < 4; i++) {
        void *c = find_nested(cEsc, esc_names[i]);
        if (c && (orig_esc[i] = (t_movenext)swap_method(il2cpp_class_get_method_from_name(c, "MoveNext", 0), esc_hooks[i], "MoveNext"))) nesc++;
    }
    orig_update = (t_update)swap_method(il2cpp_class_get_method_from_name(cDays, "Update", 0), (void *)hk_update, "Update");

    char b[300];
    wsprintfA(b, "init ok: vt=%d update=%d movenext=%d esc=%d restart=%d ts=%d axis=%d | restart=0x%x skip=0x%x auto=%d speed=%d",
              g_vt_patched, orig_update != 0, orig_movenext != 0, nesc, fn_restart != 0, set_ts != 0,
              s_mouse_x != 0, k_restart, k_skip, auto_skip, speed);
    logs(b);
    return 0;
}

BOOL WINAPI DllMain(void *inst, u32 reason, void *res) {
    (void)res; (void)inst;
    if (reason == 1) {
        char sys[300]; sys[0] = 0;
        if (!GetSystemDirectoryA(sys, 260)) scat(sys, "C:\\Windows\\System32");  // Windows может стоять не на C:
        scat(sys, "\\version.dll");
        void *real = LoadLibraryA(sys);
        for (int i = 0; i < 17; i++) p_real[i] = real ? GetProcAddress(real, real_names[i]) : 0;

        GetModuleFileNameA(0, g_dir, sizeof g_dir);  // путь к exe игры
        int last = 0; for (int i = 0; g_dir[i]; i++) if (g_dir[i] == '\\' || g_dir[i] == '/') last = i;
        g_dir[last + 1] = 0;
        g_ini[0] = 0; scat(g_ini, g_dir); scat(g_ini, "speedrun.ini");
        g_log[0] = 0; scat(g_log, g_dir); scat(g_log, "speedrun.log");
        g_best[0] = 0; scat(g_best, g_dir); scat(g_best, "best_seeds.ini");

        if (!cfg("mod", "enabled", 1)) return 1;
        k_restart = cfg("keys", "restart", 0x52);  // R
        k_skip = cfg("keys", "skip", 0x20);        // пробел
        auto_skip = cfg("mod", "auto_skip", 0);
        speed = cfg("mod", "skip_speed", 20);
        if (speed < 2) speed = 2;
        if (speed > 50) speed = 50;
        scan_key = cfg("scan", "key", 0x78);          // F9
        scan_from = cfg("scan", "from", 0);
        scan_count = cfg("scan", "count", 30000);
        scan_per_frame = cfg("scan", "per_frame", 25);
        CreateThread(0, 0, init_thread, 0, 0, 0);
    }
    return 1;
}
