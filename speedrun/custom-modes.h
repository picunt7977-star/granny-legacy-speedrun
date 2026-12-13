// Пользовательские сложности поверх Hollow. Native Diff всегда остаётся 0..5:
// дополнительные позиции ползунка существуют только в интерфейсе мода.
static void *cm_granny_class, *cm_grandpa_class, *cm_eyes_class, *cm_ec_type;
static void *cm_menu_seen;
static t_update cm_orig_menu_start, cm_orig_menu_update, cm_orig_menu_play;
static t_update cm_orig_granny, cm_orig_grandpa, cm_orig_eyes;
static const void *cm_slider_get, *cm_slider_set, *cm_slider_max, *cm_tmp_set;
static int cm_menu_choice = -1;
static int (*cm_field_type)(const void *);
static void *(*cm_field_get_type)(void *);
static int cm_api_ready;
static const void *cm_sensor_player, *cm_comp_transform;
static int cm_blind_reported, cm_blind_noise_reported;

// Запись допускается только в поле ожидаемого типа, без фиксированных оффсетов.
static void *cm_field(void *obj, const char *name, int expected) {
    if (!obj || !p_fld || !p_fld_off || !p_obj_cls || !cm_field_get_type || !cm_field_type) return 0;
    // Main-thread callbacks. Names are string literals. Never retain scene objects here.
    typedef struct { void *cls; const char *name; int type; u64 offset; } Field;
    static Field cache[128];
    void *cls = p_obj_cls(obj);
    if (!cls) return 0;
    unsigned slot = (unsigned)(((u64)cls >> 4) ^ (u64)name ^ ((u64)name >> 7)) & 127;
    Field *empty = 0;
    for (unsigned i = 0; i < 8; ++i) {
        Field *entry = &cache[(slot + i) & 127];
        if (!entry->cls) { empty = entry; break; }
        if (entry->cls == cls && entry->name == name && entry->type == expected)
            return (char *)obj + entry->offset;
    }
    void *f = p_fld(cls, name);
    if (!f || cm_field_type(cm_field_get_type(f)) != expected) return 0;
    u64 offset = p_fld_off(f);
    if (empty) *empty = (Field){cls, name, expected, offset};
    return (char *)obj + offset;
}
static void *cm_ref(void *obj, const char *name) {
    void *p = obj_field_ptr(obj, name); return p ? *(void **)p : 0;
}
static void cm_bool(void *obj, const char *name, int v) {
    unsigned char *p = cm_field(obj, name, 0x02 /*BOOLEAN*/); if (p) *p = v != 0;
}
static void cm_float(void *obj, const char *name, float v) {
    float *p = cm_field(obj, name, 0x0c /*R4*/); if (p) *p = v;
}
static float cm_max(float a, float b) { return a > b ? a : b; }
static void cm_reduce(void *obj, const char *name, float factor, float ceiling) {
    float *p = cm_field(obj, name, 0x0c);
    if (p && *p > 0) { float v = *p * factor; *p = v < ceiling ? v : ceiling; }
}
static int cm_choice(void) {
    int v = cfg("challenge", "mode", 0); return v >= 0 && v <= 2 ? v : 0;
}
static void cm_save_choice(int mode) {
    if (mode == cm_choice()) return;
    char b[16]; wsprintfA(b, "%d", mode);
    WritePrivateProfileStringA("challenge", "mode", b, g_ini);
}
static void cm_slider_value(void *slider, float v) {
    void *a[1] = {&v}; inv(cm_slider_set, slider, a);
}
static float cm_slider_value_get(void *slider) {
    void *v = inv(cm_slider_get, slider, 0);
    return v ? *(float *)((char *)v + 0x10) : 0;
}

static void cm_menu_start(void *self, const void *mi) {
    cm_menu_seen = 0;
    cm_orig_menu_start(self, mi);
}
static void cm_menu_update(void *self, const void *mi) {
    void *slider = cm_ref(self, "Difficulty");
    if (!slider || !cm_api_ready) { cm_orig_menu_update(self, mi); return; }
    if (self != cm_menu_seen) {
        cm_menu_seen = gc_scene_keep(self);
        void *a[1]; float maximum = 7; a[0] = &maximum;
        inv(cm_slider_max, slider, a);
        int selected = cm_choice();
        if (selected) cm_slider_value(slider, 5.0f + selected);
        cm_menu_choice = -1;
    }
    int selection = (int)(cm_slider_value_get(slider) + 0.5f);
    if (selection < 0) selection = 0;
    if (selection > 7) selection = 7;
    int mode = selection >= 6 ? selection - 5 : 0;
    if (selection != cm_menu_choice) {
        cm_save_choice(mode); cm_menu_choice = selection;
    }
    // Штатный код и загружаемая сцена всегда видят корректный Hollow = 5.
    if (mode) cm_slider_value(slider, 5);
    cm_orig_menu_update(self, mi);
    if (mode) {
        pref_set("Diff", 5);
        cm_slider_value(slider, (float)selection);
        void *label = cm_ref(self, "Diff_Text");
        void *a[1] = {h_str(mode == 1 ? "Difficulty : Abyss" : "Difficulty : Blind Fury")};
        if (label) inv(cm_tmp_set, label, a);
    }
}
static void custom_modes_prepare_restart(void) {
    if (cm_choice()) pref_set("Diff", 5);
}
static void cm_menu_play(void *self, const void *mi) {
    int selection = -1;
    // Нормализуем значение и перед запуском: Play может сработать между Update.
    void *slider = cm_ref(self, "Difficulty");
    if (slider && cm_api_ready) {
        int s = (int)(cm_slider_value_get(slider) + 0.5f); selection = s;
        cm_save_choice(s >= 6 && s <= 7 ? s - 5 : 0);
        if (s >= 6) cm_slider_value(slider, 5);
    }
    custom_modes_prepare_restart();
    cm_orig_menu_play(self, mi);
    if (slider && selection >= 6) cm_slider_value(slider, (float)selection);
}

#define CM_MAX_AI 8
static struct {
    void *self;
    float walk, run, walk_anim, run_anim, door, noise, search, trap;
    int mode;
} cm_ai[CM_MAX_AI];
static int cm_nai, cm_profile_logged;
static void cm_read_base(void *obj, const char *field, float *out, float fallback) {
    float *v = cm_field(obj, field, 0x0c); *out = v ? *v : fallback;
}
static void cm_apply_ai(void *self) {
    if (!cm_mode) return;
    int k = 0;
    for (; k < cm_nai; k++) if (cm_ai[k].self == self) break;
    if (k == cm_nai) {
        if (cm_nai == CM_MAX_AI) return;
        cm_ai[k].self = gc_scene_keep(self); cm_ai[k].mode = cm_mode; cm_nai++;
        cm_read_base(self, "Walk_Speed", &cm_ai[k].walk, 3);
        cm_read_base(self, "Run_Speed", &cm_ai[k].run, 5);
        cm_read_base(self, "Walk_Anim", &cm_ai[k].walk_anim, 1);
        cm_read_base(self, "Run_Anim", &cm_ai[k].run_anim, 1);
        cm_read_base(self, "TimerMaxDoor", &cm_ai[k].door, 1);
        cm_read_base(self, "TimerMaxNoise", &cm_ai[k].noise, 3);
        cm_read_base(self, "MaxSearch", &cm_ai[k].search, 10);
        cm_read_base(self, "TimerMaxTrap", &cm_ai[k].trap, 20);
        char b[128]; wsprintfA(b, "challenge: AI base walk=%d run=%d door=%d ms",
            (int)(cm_ai[k].walk*100), (int)(cm_ai[k].run*100), (int)(cm_ai[k].door*1000)); logs(b);
    }
    float walk = cm_mode == 1 ? cm_max(cm_ai[k].walk * 1.45f, 6.8f) : cm_max(cm_ai[k].walk * 1.8f, 10);
    float run = cm_mode == 1 ? cm_max(cm_ai[k].run * 1.5f, 10.5f) : cm_max(cm_ai[k].run * 2.0f, 14);
    cm_float(self, "Walk_Speed", walk);
    cm_float(self, "Run_Speed", run);
    cm_float(self, "Walk_Anim", cm_ai[k].walk_anim * (walk / cm_max(cm_ai[k].walk, 1)));
    cm_float(self, "Run_Anim", cm_ai[k].run_anim * (run / cm_max(cm_ai[k].run, 1)));
    cm_float(self, "TimerMaxDoor", cm_max(cm_ai[k].door * 0.35f, 0.12f));
    cm_float(self, "TimerMaxNoise", cm_max(cm_ai[k].noise * 0.4f, 0.4f));
    cm_float(self, "MaxSearch", cm_ai[k].search * 1.5f);
    if (cm_mode == 1) cm_float(self, "TimerMaxTrap", cm_max(cm_ai[k].trap * 0.5f, 5));
}
static int cm_is_true(void *obj, const char *name) {
    unsigned char *p = cm_field(obj, name, 0x02); return p && *p;
}
static void cm_blind_sight_off(void *self) {
    void *eyes = cm_ref(self, "EnemyVision");
    cm_bool(eyes, "Seeing", 0);
    cm_bool(eyes, "IsChasing", 0);
    cm_float(eyes, "TimerStopVision", 0);
    // AI.FixedUpdate включает погоню самостоятельно, даже без Eyes_Granny.
    // Состояния IsFollowingSound и NoiseObj здесь сохраняются для слуха.
    if (!cm_is_true(self, "CaughtPlayer")) cm_bool(self, "IsChasing", 0);
}
static int cm_blind_in_reach(void *self) {
    if (!cm_sensor_player || !cm_comp_transform || !m_getpos) return 0;
    // Родной короткий луч должен попасть в игрока: стены и закрытые двери
    // остаются препятствием. Это проверка контакта, а не дальнее обнаружение.
    if (!cm_is_true(self, "PlayerTouchedRay")) return 0;
    float *range = cm_field(self, "DistanceJumpscare", 0x0c);
    if (!range || *range <= 0) return 0;
    void *player = cm_ref(self, "Player");
    void *tr = inv(cm_comp_transform, self, 0);
    if (!player || !tr) return 0;
    void *a = inv(m_getpos, tr, 0);
    if (!a) return 0;
    float *v = (float *)((char *)a + 0x10);
    float x = v[0], y = v[1], z = v[2];
    void *b = inv(m_getpos, player, 0);
    if (!b) return 0;
    v = (float *)((char *)b + 0x10);
    x -= v[0]; y -= v[1]; z -= v[2];
    return x*x + y*y + z*z <= *range * *range;
}
static void chase_alert(void *self) {
    if (!alert_source && !hunt_backup) return;
    int active=cm_mode==2 ? cm_is_true(self,"IsFollowingSound") : cm_is_true(self,"IsChasing");
    int started=active && !alert_active;
    alert_active=active;
    int caught=active && cm_is_true(self,"CaughtPlayer");
    u64 now=GetTickCount64();
    hunt_signal(active && !caught,now);
    if (!alert_source || !started || caught) return;
    if (now<alert_until) return;
    alert_until=now+1800;
    if (!obj_bool(alert_playing,alert_source)) inv(alert_play,alert_source,0);
}
static void cm_granny_fixed(void *self, const void *mi) {
    cm_apply_ai(self);
    if (cm_mode != 2) { cm_orig_granny(self, mi); chase_alert(self); return; }
    if (!cm_blind_reported) {
        logs("challenge: blind sensing v2 (sound + native contact attack)"); cm_blind_reported = 1;
    }
    cm_blind_sight_off(self);
    unsigned char *close = cm_field(self, "PlayerClose", 0x02);
    unsigned char was_close = close ? *close : 0;
    // Этот флаг заполняет триггер близости. В штатном коде он запускает
    // зрительную погоню через PlayerTouchedRay, независимо от компонента глаз.
    if (close) *close = 0;
    cm_orig_granny(self, mi);
    if (close) *close = was_close;
    cm_blind_sight_off(self);
    chase_alert(self);
    if (!cm_blind_noise_reported && cm_is_true(self, "IsFollowingSound")) {
        logs("challenge: blind sound target acquired"); cm_blind_noise_reported = 1;
    }
    // Обычная ветка удара проверяет Eyes.Seeing и IsChasing. SensorPlayer
    // запускает тот же родной удар без этих зрительных условий, сохраняя
    // проверки укрытий, оглушения, смерти, других анимаций и активных препятствий.
    if (!cm_is_true(self, "CaughtPlayer") && cm_blind_in_reach(self)) {
        inv(cm_sensor_player, self, 0);
        if (cm_is_true(self, "CaughtPlayer")) logs("challenge: blind contact attack started");
    }
}
static void cm_grandpa_fixed(void *self, const void *mi) {
    // Blind Fury меняет только Granny; дед остаётся в выбранной игроком конфигурации.
    if (cm_mode == 1) cm_apply_ai(self);
    cm_orig_grandpa(self, mi);
}
static void cm_eyes_fixed(void *self, const void *mi) {
    if (cm_mode == 2) {
        // Подавляем только штатное зрение. Звуковые цели и атака вблизи работают сами.
        cm_bool(self, "Seeing", 0);
        cm_bool(self, "IsChasing", 0);
        cm_float(self, "TimerStopVision", 0);
        return;
    }
    if (cm_mode == 1) {
        float *p = cm_field(self, "MaxVisionConvinced", 0x0c);
        if (p && *p > 0.08f) *p = 0.08f;
    }
    cm_orig_eyes(self, mi);
}
static void custom_modes_scene(void) {
    cm_mode = cm_choice(); cm_nai = 0; cm_profile_logged = 0;
    cm_blind_reported = cm_blind_noise_reported = 0;
    for (int i = 0; i < CM_MAX_AI; i++) cm_ai[i].self = 0;
    if (!cm_mode) return;
    logs(cm_mode == 1 ? "challenge: ABYSS active (Hollow+)" : "challenge: BLIND FURY active (no vision)");
}
static void custom_modes_frame(void) {
    if (!cm_mode || cm_profile_logged || !cm_ec_type) return;
    void *arr = find_all(cm_ec_type, 1);
    if (!arr) return;
    u64 n = *(u64 *)((char *)arr + 0x18);
    for (u64 i = 0; i < n; i++) {
        void *ec = ((void **)((char *)arr + 0x20))[i];
        cm_reduce(ec, "MaxTimerRecoverGranny", cm_mode == 1 ? 0.25f : 0.2f, cm_mode == 1 ? 5 : 4);
        if (cm_mode == 1) cm_reduce(ec, "MaxTimerRecoverGrandpa", 0.25f, 5);
    }
    cm_profile_logged = n != 0;
}

static void custom_modes_init(void *ga, void *dom, void *img) {
    cm_field_type = (int (*)(const void *))GetProcAddress(ga, "il2cpp_type_get_type");
    cm_field_get_type = (void *(*)(void *))GetProcAddress(ga, "il2cpp_field_get_type");
    t_asm_open ao = (t_asm_open)GetProcAddress(ga, "il2cpp_domain_assembly_open");
    t_asm_img ai = (t_asm_img)GetProcAddress(ga, "il2cpp_assembly_get_image");
    void *audio=find_cls(dom,ao,ai,"UnityEngine.AudioModule","UnityEngine","AudioSource");
    if (audio && c_GameObject && h_class_type && h_type_obj_raw) {
        alert_type=h_type_obj(h_class_type(audio));
        alert_get=h_meth(c_GameObject,"GetComponent",1);
        alert_play=h_meth(audio,"Play",0);
        alert_playing=h_meth(audio,"get_isPlaying",0);
        hunt_clip=h_meth(audio,"get_clip",0);
        hunt_set_clip=h_meth(audio,"set_clip",1);
        hunt_loop=h_meth(audio,"set_loop",1);
        hunt_gain=h_meth(audio,"set_volume",1);
        hunt_get_gain=h_meth(audio,"get_volume",0);
        hunt_stop=h_meth(audio,"Stop",0);
    }
    void *menu = h_cls(img, "", "MainMenu");
    cm_granny_class = h_cls(img, "", "AI_Granny");
    cm_grandpa_class = h_cls(img, "", "AI_Grandpa");
    cm_eyes_class = h_cls(img, "", "Eyes_Granny");
    cm_sensor_player = cm_granny_class ? h_meth(cm_granny_class, "SensorPlayer", 0) : 0;
    cm_comp_transform = c_Comp ? h_meth(c_Comp, "get_transform", 0) : 0;
    void *ec = h_cls(img, "", "EnemyController");
    if (ec) cm_ec_type = h_type_obj(h_class_type(ec));
    void *slider = find_cls(dom, ao, ai, "UnityEngine.UI", "UnityEngine.UI", "Slider");
    void *tmp = find_cls(dom, ao, ai, "Unity.TextMeshPro", "TMPro", "TMP_Text");
    if (slider) {
        cm_slider_get = h_meth(slider, "get_value", 0);
        cm_slider_set = h_meth(slider, "SetValueWithoutNotify", 1);
        cm_slider_max = h_meth(slider, "set_maxValue", 1);
    }
    if (tmp) cm_tmp_set = h_meth(tmp, "set_text", 1);
    cm_api_ready = cm_slider_get && cm_slider_set && cm_slider_max && cm_tmp_set;
    if (menu && cm_api_ready) {
        cm_orig_menu_start = (t_update)swap_method(h_meth(menu, "Start", 0), (void *)cm_menu_start, "Start");
        cm_orig_menu_update = (t_update)swap_method(h_meth(menu, "Update", 0), (void *)cm_menu_update, "Update");
        cm_orig_menu_play = (t_update)swap_method(h_meth(menu, "OnClickPlay", 0), (void *)cm_menu_play, "OnClickPlay");
    }
    if (cm_granny_class) cm_orig_granny = (t_update)swap_method(h_meth(cm_granny_class, "FixedUpdate", 0), (void *)cm_granny_fixed, "FixedUpdate");
    if (cm_grandpa_class) cm_orig_grandpa = (t_update)swap_method(h_meth(cm_grandpa_class, "FixedUpdate", 0), (void *)cm_grandpa_fixed, "FixedUpdate");
    if (cm_eyes_class) cm_orig_eyes = (t_update)swap_method(h_meth(cm_eyes_class, "FixedUpdate", 0), (void *)cm_eyes_fixed, "FixedUpdate");
    char b[160]; wsprintfA(b, "challenge: hooks menu=%d play=%d granny=%d grandpa=%d eyes=%d",
        cm_orig_menu_update != 0, cm_orig_menu_play != 0, cm_orig_granny != 0, cm_orig_grandpa != 0, cm_orig_eyes != 0); logs(b);
    // Диагностика локальной сборки: только RVA кода, без пользовательских данных.
    if (cfg("challenge", "debug", 0)) {
        static const char *names[] = {"FixedUpdate", "SensorPlayer", "ChaseAction", "LookAtThings"};
        for (int i = 0; i < 4; i++) {
            void *m = h_meth(cm_granny_class, names[i], 0);
            if (m) { wsprintfA(b, "challenge debug: %s rva=%x", names[i], (u32)((char *)((void **)m)[0] - (char *)ga)); logs(b); }
        }
    }
}
