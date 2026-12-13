// Дополнения к спидран-моду (настройки — секции [finish] [crosshair] [stretch] [boost] [sound] в speedrun.ini):
//  * экран RUN COMPLETE со статистикой рана (время, PB, концовка, версия, сложность, сид, модификаторы, попытка)
//    + история ранов в runs.txt и личные рекорды в pb.ini
//  * прицел как в Minecraft (белый «+»), повторяет состояние родного прицела (видимость/цвет)
//  * растяг: соотношение сторон камеры 4:3 (или любое) на весь экран 16:9 — как растянутое разрешение
//  * буст FPS: без vsync и лимита кадров, без теней/сглаживания/отражений, текстуры попроще
//  * без звука удара Granny при смерти (GameManager/EnemyController/HitGranny)
// Подключается в speedrun.c после hud.h / scan.h / auto.h.

typedef struct { u16 y, mo, dow, d, h, mi, s, ms; } SYSTIME;
__declspec(dllimport) void WINAPI GetLocalTime(SYSTIME *);
__declspec(dllimport) BOOL WINAPI WritePrivateProfileStringA(const char *, const char *, const char *, const char *);

typedef void (*t_ic_int)(int);
typedef void (*t_ic_float)(float);
typedef void *(*t_ic_obj)(void);
typedef void (*t_ic_obj_float)(void *, float);
typedef void (*t_ic_obj_bool)(void *, unsigned char);
typedef void (*t_ic_int_obj)(void *, int);
typedef void (*t_ic_obj_bool_s)(unsigned char);
typedef unsigned char (*t_ic_getb)(void);
typedef float (*t_ic_getf)(void);
typedef int (*t_ic_geti)(void);
static t_ic_getb fog_get; static t_ic_obj_bool_s fog_set;
static t_ic_getf fog_gs, fog_ge, fog_gd; static t_ic_float fog_ss, fog_se, fog_sd;
static t_ic_geti fog_gm;

static t_ic_int q_target_fps, q_vsync, q_shadows, q_pixel_lights, q_aa, q_aniso, q_tex_limit, q_tex_mip, q_refl, q_soft;
static t_ic_float q_shadow_dist, q_lod_bias;
static t_ic_obj cam_main;
static t_ic_obj_float cam_set_aspect;
static float (*cam_get_aspect)(void *);
static t_ic_obj_bool beh_enable;
static const void *m_get_color;
static void *ty_Camera, *ty_PPLayer;
static t_ic_int q_max_queued;
static t_ic_obj_float cam_far;
static t_ic_obj_bool cam_hdr, cam_msaa, cam_occl;
static void *ty_GameObject;
static void *ty_TMP;
typedef void *(*t_fld_name)(void *, const char *);
typedef u64 (*t_fld_off)(void *);
typedef void *(*t_obj_cls)(void *);
static t_fld_name p_fld; static t_fld_off p_fld_off; static t_obj_cls p_obj_cls;
static const char *(*x_cls_name)(void *);
static void *ty_PPVol;
static const void *m_tmp_text;
static int is_wine;
typedef unsigned char (*t_ic_active)(void *);
static t_ic_active go_active_self,go_hierarchy;
static char g_pb[600], g_runs[600];

static void extras_init(void *ga) {
    typedef void *(*t_ric)(const char *);
    t_ric ric = (t_ric)GetProcAddress(ga, "il2cpp_resolve_icall");
    if (!ric) return;
    q_target_fps = (t_ic_int)ric("UnityEngine.Application::set_targetFrameRate");
    q_vsync = (t_ic_int)ric("UnityEngine.QualitySettings::set_vSyncCount");
    q_shadows = (t_ic_int)ric("UnityEngine.QualitySettings::set_shadows");
    q_shadow_dist = (t_ic_float)ric("UnityEngine.QualitySettings::set_shadowDistance");
    q_pixel_lights = (t_ic_int)ric("UnityEngine.QualitySettings::set_pixelLightCount");
    q_aa = (t_ic_int)ric("UnityEngine.QualitySettings::set_antiAliasing");
    q_aniso = (t_ic_int)ric("UnityEngine.QualitySettings::set_anisotropicFiltering");
    q_lod_bias = (t_ic_float)ric("UnityEngine.QualitySettings::set_lodBias");
    q_tex_limit = (t_ic_int)ric("UnityEngine.QualitySettings::set_masterTextureLimit");
    q_tex_mip = (t_ic_int)ric("UnityEngine.QualitySettings::set_globalTextureMipmapLimit");
    q_refl = (t_ic_int)ric("UnityEngine.QualitySettings::set_realtimeReflectionProbes");
    q_soft = (t_ic_int)ric("UnityEngine.QualitySettings::set_softParticles");
    cam_main = (t_ic_obj)ric("UnityEngine.Camera::get_main");
    go_hierarchy=(t_ic_active)ric("UnityEngine.GameObject::get_activeInHierarchy");
    go_active_self = (t_ic_active)ric("UnityEngine.GameObject::get_activeSelf");
    p_fld = (t_fld_name)GetProcAddress(ga, "il2cpp_class_get_field_from_name");
    p_fld_off = (t_fld_off)GetProcAddress(ga, "il2cpp_field_get_offset");
    p_obj_cls = (t_obj_cls)GetProcAddress(ga, "il2cpp_object_get_class");
    x_cls_name = (const char *(*)(void *))GetProcAddress(ga, "il2cpp_class_get_name");
    fog_get = (t_ic_getb)ric("UnityEngine.RenderSettings::get_fog");
    fog_set = (t_ic_obj_bool_s)ric("UnityEngine.RenderSettings::set_fog");
    fog_gs = (t_ic_getf)ric("UnityEngine.RenderSettings::get_fogStartDistance");
    fog_ge = (t_ic_getf)ric("UnityEngine.RenderSettings::get_fogEndDistance");
    fog_gd = (t_ic_getf)ric("UnityEngine.RenderSettings::get_fogDensity");
    fog_gm = (t_ic_geti)ric("UnityEngine.RenderSettings::get_fogMode");
    fog_ss = (t_ic_float)ric("UnityEngine.RenderSettings::set_fogStartDistance");
    fog_se = (t_ic_float)ric("UnityEngine.RenderSettings::set_fogEndDistance");
    fog_sd = (t_ic_float)ric("UnityEngine.RenderSettings::set_fogDensity");
    {   // под Wine/Proton FPS рисует DXVK — свой счётчик нужен только на настоящей Windows
        void *nt = GetModuleHandleA("ntdll.dll");
        is_wine = nt && GetProcAddress(nt, "wine_get_version");
    }
    q_max_queued = (t_ic_int)ric("UnityEngine.QualitySettings::set_maxQueuedFrames");
    cam_far = (t_ic_obj_float)ric("UnityEngine.Camera::set_farClipPlane");
    cam_hdr = (t_ic_obj_bool)ric("UnityEngine.Camera::set_allowHDR");
    cam_msaa = (t_ic_obj_bool)ric("UnityEngine.Camera::set_allowMSAA");
    cam_occl = (t_ic_obj_bool)ric("UnityEngine.Camera::set_useOcclusionCulling");
    cam_get_aspect = (float (*)(void *))ric("UnityEngine.Camera::get_aspect");
    cam_set_aspect = (t_ic_obj_float)ric("UnityEngine.Camera::set_aspect");
    beh_enable = (t_ic_obj_bool)ric("UnityEngine.Behaviour::set_enabled");
    if (c_GameObject) ty_GameObject = h_type_obj(h_class_type(c_GameObject));
    {
        void *dom = ((void *(*)(void))GetProcAddress(ga, "il2cpp_domain_get"))();
        t_asm_open ao = (t_asm_open)GetProcAddress(ga, "il2cpp_domain_assembly_open");
        t_asm_img ai = (t_asm_img)GetProcAddress(ga, "il2cpp_assembly_get_image");
        void *cCam = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Camera");
        if (cCam) ty_Camera = h_type_obj(h_class_type(cCam));
        void *cTMP = find_cls(dom, ao, ai, "Unity.TextMeshPro", "TMPro", "TextMeshProUGUI");
        if (cTMP) { ty_TMP = h_type_obj(h_class_type(cTMP)); m_tmp_text = h_meth(cTMP, "get_text", 0); }
        void *cVol = find_cls(dom, ao, ai, "Unity.Postprocessing.Runtime", "UnityEngine.Rendering.PostProcessing", "PostProcessVolume");
        if (cVol) ty_PPVol = h_type_obj(h_class_type(cVol));
        void *cPP = find_cls(dom, ao, ai, "Unity.Postprocessing.Runtime", "UnityEngine.Rendering.PostProcessing", "PostProcessLayer");
        if (cPP) ty_PPLayer = h_type_obj(h_class_type(cPP));
    }
    if (c_Image) m_get_color = h_meth(c_Image, "get_color", 0);  // il2cpp ищет и в родителях (Graphic)
    g_pb[0] = 0; scat(g_pb, g_dir); scat(g_pb, "pb.ini");
    g_runs[0] = 0; scat(g_runs, g_dir); scat(g_runs, "runs.txt");
    char b[200];
    wsprintfA(b, "EXTRAS api: fps=%d vsync=%d shadows=%d cam=%d/%d/%d color=%d pp=%d far=%d queue=%d tmp=%d vol=%d fld=%d wine=%d", q_target_fps != 0, q_vsync != 0,
              q_shadows != 0, cam_main != 0, cam_set_aspect != 0, ty_Camera != 0, m_get_color != 0, ty_PPLayer != 0, cam_far != 0, q_max_queued != 0,
              m_tmp_text != 0, ty_PPVol != 0, p_fld && p_fld_off && p_obj_cls, is_wine);
    logs(b);
}

// ---------- поиск объектов сцены по имени ----------
static void *find_all(void *type, int inactive) {
    if (!m_findall || !type) return 0;
    unsigned char inc = (unsigned char)inactive;
    void *a[2] = {type, &inc};
    return inv(m_findall, 0, a);
}
static int obj_name_is(void *o, const char *name) {
    char nm[64]; str_to_ascii(inv(m_getname, o, 0), nm, 64);
    return streq(nm, name);
}

// ---------- центрированные элементы HUD ----------
static void place_c(void *go, float x, float y, float w, float h) {  // от центра экрана, y вверх
    void *rt = tr_of(go);
    if (m_anchor_min) set_v2(m_anchor_min, rt, 0.5f, 0.5f);
    if (m_anchor_max) set_v2(m_anchor_max, rt, 0.5f, 0.5f);
    if (m_pivot) set_v2(m_pivot, rt, 0.5f, 0.5f);
    set_v2(m_anch_pos, rt, x, y);
    set_v2(m_size, rt, w, h);
}
static void *image_c(void *parent, float x, float y, float w, float h, float r, float g, float b, float a) {
    void *img = make_image(parent, "c", 0, 0, 1, 1, r, g, b, a);
    place_c(last_go, x, y, w, h);
    return img;
}

// ---------- прицел как в Minecraft: чёткий белый «+» ----------
static void *ch_orig, *ch_orig_go, *ch_h, *ch_v;
static float ch_written[4], ch_game[4];
static int ch_shown = -1;

static void crosshair_scene(void) {
    ch_orig = ch_orig_go = ch_h = ch_v = 0; ch_shown = -1;
    if (!cfg("crosshair", "minecraft", 1) || !hud_root || !ty_Image) return;
    void *arr = find_all(ty_Image, 1);
    if (!arr) return;
    u64 n = *(u64 *)((char *)arr + 0x18);
    for (u64 i = 0; i < n; i++) {
        void *img = ((void **)((char *)arr + 0x20))[i];
        if (img && obj_name_is(img, "Crosshair")) { ch_orig = gc_scene_keep(img); break; }
    }
    if (!ch_orig) { logs("crosshair: original not found"); return; }
    ch_orig_go = gc_scene_keep(inv(m_comp_go, ch_orig, 0));
    // чётные размеры — линии ложатся ровно на пиксели (центр экрана целый), без размытия
    int isz = cfg("crosshair", "size", 12), ith = cfg("crosshair", "thickness", 2);
    isz += isz & 1; ith += ith & 1;
    float sz = (float)isz, th = (float)ith;
    ch_h = image_c(hud_root, 0, 0, sz, th, 1, 1, 1, 0);
    ch_v = image_c(hud_root, 0, 0, th, sz, 1, 1, 1, 0);
    for (int i = 0; i < 4; i++) ch_written[i] = -1, ch_game[i] = 1;
    logs("crosshair: minecraft on");
}

static void crosshair_frame(void) {
    if (!ch_orig || !ch_h) return;
    static u64 last_check;
    u64 now=frame_now;
    if(now-last_check<7 && ch_shown>=0)return;
    last_check=now;
    int act = go_hierarchy && ch_orig_go ? go_hierarchy(ch_orig_go) : obj_bool(m_active_h, ch_orig_go);
    if (m_get_color) {
        void *box = inv(m_get_color, ch_orig, 0);
        if (box) {
            float *c = (float *)((char *)box + 0x10);
            int changed = 0;
            for (int i = 0; i < 4; i++) if (c[i] != ch_written[i]) changed = 1;
            if (changed) {  // цвет поменяла игра (подсветка предмета и т.п.) — запоминаем, родной прячем
                for (int i = 0; i < 4; i++) ch_game[i] = c[i];
                set_color(ch_orig, c[0], c[1], c[2], 0);
                ch_written[0] = c[0]; ch_written[1] = c[1]; ch_written[2] = c[2]; ch_written[3] = 0;
                ch_shown = -1;
            }
        }
    }
    int show = act && ch_game[3] > 0.01f;   // от родного прицела берём только видимость
    if (show == ch_shown) return;
    set_color(ch_h, 1, 1, 1, show ? 1.0f : 0);
    set_color(ch_v, 1, 1, 1, show ? 1.0f : 0);
    ch_shown = show;
}

// ---------- растяг ----------
static float stretch_aspect;
static void *cams[32];
static int ncams;
static u64 stretch_next;
static float checked_ratio;
static void *live_cam;
static void stretch_scene(void) {
    ncams = 0; stretch_next=0; live_cam=0;
    if (!ty_Camera) return;
    void *arr = find_all(ty_Camera, 1);
    if (!arr) return;
    u64 n = *(u64 *)((char *)arr + 0x18);
    for (u64 i = 0; i < n && ncams < 32; i++) {
        void *c = ((void **)((char *)arr + 0x20))[i];
        if (c) cams[ncams++] = gc_scene_keep(c);
    }
    char b[48]; wsprintfA(b, "cameras: %d", ncams); logs(b);
}
static void stretch_frame(void) {
    if (stretch_aspect <= 0 || !cam_set_aspect) return;
    u64 now=frame_now;
    // Refresh all cameras on scene/ratio change; monitor the active one every frame.
    if(!cam_get_aspect || !cam_main || now>=stretch_next || checked_ratio!=stretch_aspect){
        stretch_next=now+100;
        checked_ratio=stretch_aspect;
        live_cam=cam_main?gc_scene_keep(cam_main()):0;
        for(int i=0;i<ncams;i++)
            if(cams[i] && cams[i]!=live_cam && (!cam_get_aspect || cam_get_aspect(cams[i])!=stretch_aspect))
                cam_set_aspect(cams[i],stretch_aspect);
        if(!live_cam)stretch_next=0;
    }
    if(live_cam && (!cam_get_aspect || cam_get_aspect(live_cam)!=stretch_aspect))
        cam_set_aspect(live_cam,stretch_aspect);
}

// ---------- буст FPS ----------
static void boost_cameras(void) {  // после stretch_scene (камеры уже собраны)
    if (!cfg("boost", "enabled", 0)) return;
    int far = cfg("boost", "far_clip", 30);
    for (int i = 0; i < ncams; i++) {
        if (cam_far && far > 0) cam_far(cams[i], (float)far);
        if (cam_hdr) cam_hdr(cams[i], 0);
        if (cam_msaa) cam_msaa(cams[i], 0);
        if (cam_occl) cam_occl(cams[i], 1);
    }
    // пост-обработка (PostProcessLayer) гоняет полноэкранные проходы каждый кадр, даже с выключенными эффектами
    int pp = 0;
    if (cfg("boost", "no_postfx", 1) && ty_PPLayer && beh_enable) {
        void *arr = find_all(ty_PPLayer, 1);
        if (arr) {
            u64 n = *(u64 *)((char *)arr + 0x18);
            for (u64 i = 0; i < n; i++) { void *l = ((void **)((char *)arr + 0x20))[i]; if (l) { beh_enable(l, 0); pp++; } }
        }
    }
    char b[64]; wsprintfA(b, "boost: far=%d cams=%d postfx off=%d", far, ncams, pp); logs(b);
}
static void boost_apply(void) {
    // снятие лимита кадров на графику не влияет — отдельной настройкой
    if (cfg("boost", "unlock_fps", 1)) {
        if (q_target_fps) q_target_fps(cfg("boost", "fps_limit", -1));   // -1 = без лимита
        if (q_vsync) q_vsync(0);
    }
    // безопасный буст: на картинку не влияет — процессор не ждёт видеокарту
    if (cfg("boost", "safe", 1) && q_max_queued) q_max_queued(cfg("boost", "queued_frames", 3));
    if (!cfg("boost", "enabled", 0)) return;  // остальное портит картинку — выключено
    if (cfg("boost", "no_shadows", 1)) {
        if (q_shadows) q_shadows(0);
        if (q_shadow_dist) q_shadow_dist(0.0f);
    }
    // каждый попиксельный свет = ещё один проход по каждому освещённому объекту (в сцене 35 ламп) — главный пожиратель CPU
    if (q_pixel_lights) q_pixel_lights(cfg("boost", "pixel_lights", 1));
    if (q_max_queued) q_max_queued(cfg("boost", "queued_frames", 3));  // CPU не ждёт GPU
    if (q_aa) q_aa(0);
    if (q_aniso) q_aniso(0);
    if (q_lod_bias) q_lod_bias(cfg("boost", "lod_bias", 30) / 100.0f);
    int tex = cfg("boost", "texture_reduce", 1);  // 0 — полные, 1 — вдвое меньше, 2 — вчетверо
    if (q_tex_mip) q_tex_mip(tex); else if (q_tex_limit) q_tex_limit(tex);
    if (q_refl) q_refl(0);
    if (q_soft) q_soft(0);
}

// ---------- элементы с якорем в левом верхнем углу / в центре ----------
static void *img_at(void *parent, float ax, float ay, float x, float y, float w, float h, float r, float g, float b, float a) {
    void *img = make_image(parent, "i", 0, 0, 1, 1, r, g, b, a);
    place_at(last_go, ax, ay, x, y, w, h);
    return img;
}
static void *txt_at(void *parent, float ax, float ay, float x, float y, float w, float h, int size, int align, int bold, const char *s) {
    void *t = make_text(parent, "t", 0, 0, 1, 1, size, align, bold, s);
    if (t) place_at(inv(m_comp_go, t, 0), ax, ay, x, y, w, h);
    return t;
}
#define GREY(t) do { if (t) set_color(t, .765f,.765f,.765f,1); } while (0)

// ---------- предметы в руке: объект PlayerStuff/HandHoldObjects/<…>Hand включается, когда берёшь предмет ----------
static const struct { const char *go, *name; } HANDS[] = {
    {"FlashLightHand", "Flashlight"}, {"PliersHand", "Pliers"}, {"HammerHand", "Hammer"}, {"VasHand", "Vase"},
    {"Vas2Hand", "Vase"}, {"Vas3Hand", "Vase"}, {"SafeKeyHand", "Safe key"}, {"PadlockKeyHand", "Padlock key"},
    {"InjuredRatHand", "Rat"}, {"playHouseKey", "Playhouse key"}, {"HouseKeyHand", "Master key"}, {"CodeHand", "Padlock code"},
    {"PlankHand", "Plank"}, {"CrossbowHand", "Crossbow"}, {"WeaponKeyHand", "Weapon key"}, {"ScrewdriverHand", "Screwdriver"},
    {"BatteryHand", "Battery"}, {"TB1Hand", "Teddy part"}, {"TB2Hand", "Teddy part"}, {"TB3Hand", "Teddy part"},
    {"TB4Hand", "Teddy part"}, {"MelonHand", "Melon"}, {"TeddyHand", "Teddy"}, {"Cogwheel1Hand", "Cogwheel"},
    {"Cogwheel2Hand", "Cogwheel"}, {"TextMessageHand", "Note"}, {"WinchHandleHand", "Winch handle"},
    {"OldShotgunHand", "Old shotgun"}, {"ShotgunHandP1", "Shotgun part"}, {"ShotgunHandP2", "Shotgun part"},
    {"ShotgunHandP3", "Shotgun part"}, {"ShotgunHand", "Shotgun"}, {"CarkeyHand", "Car key"}, {"EnginePartHand", "Engine part"},
    {"CarBatteryHand", "Car battery"}, {"GasolineCanHand", "Gas can"}, {"WrenchHand", "Wrench"}, {"SparkPlugHand", "Spark plug"},
    {"MeatHand", "Meat"}, {"SpecialKeyHand", "Special key"}, {"BookHand", "Book"}, {"PepperSprayHand", "Pepper spray"},
    {"RemoteControlHand", "Remote"}, {"BirdSeedBoxHand", "Bird seed"}, {"FreezeTrapHand", "Freeze trap"},
    {"PoisonTrapHand", "Poison trap"}, {"WheelCrankHand", "Wheel crank"}, {"RustyPadlockKeyHand", "Rusty key"},
    {"WoodenStickHand", "Wooden stick"}, {"SpiderMomKeyHand", "Spider key"}, {"ChainCutterHand", "Chain cutter"},
    {"ElectricCoilKeyHand", "Coil key"}, {"RoboDataHand", "Robo data"}, {"ElectricBatonHand", "Baton"},
    {"ChristmasBallHand", "Christmas ball"}, {"ChristmasBallBombHand", "Ball bomb"}, {"FuseHand", "Fuse"},
};
#define NHANDS (int)(sizeof HANDS / sizeof HANDS[0])
static void *hand_go[NHANDS];
static unsigned char hand_was[NHANDS], hand_taken[NHANDS];
static int hands_primed, poll_tick;

#define MAXSPL 24
static struct { u32 ms; const char *name; } spl[MAXSPL];
static int nspl;
static void *spl_bg, *spl_bg_rt;

// звук удара + поиск объектов рук — один проход по всем GameObject сцены
static void *alert_type, *alert_source;
static const void *alert_get, *alert_play, *alert_playing;
static int alert_active;
static u64 alert_until;
#include "chase.h"
static unsigned hand_hash(const char *s){
    unsigned hash=0;
    while(*s)hash=hash*33+(unsigned char)*s++;
    return hash&127;
}
static void scene_objects(void) {
    hunt_reset();
    int music=cfg("sound","chase_music",1) && alert_type && alert_get && alert_play && alert_playing;
    hunt_target=cfg("sound","chase_volume",35);
    if(hunt_target<5) hunt_target=5;
    if(hunt_target>100) hunt_target=100;
    alert_source=0; alert_active=0; alert_until=0;
    int alert=cfg("sound","chase_alert",1) && alert_type && alert_get && alert_play && alert_playing;
    int mute = cfg("sound", "mute_granny_hit", 1), mute_gp = cfg("sound", "mute_grandpa_hit", 0);
    for (int i = 0; i < NHANDS; i++) hand_go[i] = 0, hand_was[i] = hand_taken[i] = 0;
    hands_primed = 0; nspl = 0; spl_bg = spl_bg_rt = 0;
    if (!ty_GameObject) return;
    void *arr = find_all(ty_GameObject, 1);
    if (!arr) { logs("extras: GameObject search failed"); return; }
    u64 n = *(u64 *)((char *)arr + 0x18);
    int hands = 0;
    // Build the exact-name index once per scene, instead of scanning all hands per object.
    int first[128],link[NHANDS];
    for(int j=0;j<128;j++)((volatile int*)first)[j]=-1;
    for(int j=NHANDS-1;j>=0;j--){
        unsigned k=hand_hash(HANDS[j].go);
        link[j]=first[k];first[k]=j;
    }
    for (u64 i = 0; i < n; i++) {
        void *go = ((void **)((char *)arr + 0x20))[i];
        if (!go) continue;
        char nm[64]; str_to_ascii(inv(m_getname, go, 0), nm, 64);
        if (music && streq(nm,"GrannyHuntMusic")) hunt_bind(go);
        if (alert && streq(nm,"EnemySee")) {
            void *args[1]={alert_type};
            alert_source=gc_scene_keep(inv(alert_get,go,args));
            logs(alert_source ? "alert: EnemySee ready" : "alert: missing AudioSource");
        }
        // HitGranny — удар, GrannyJumpscare — её крик «поймала» (GrannyCaughtYou); на объектах только AudioSource
        if (m_set_active && ((mute && (streq(nm, "HitGranny") || streq(nm, "GrannyJumpscare"))) || (mute_gp && streq(nm, "HitGrandpa")))) {
            set_bool(m_set_active, go, 0);
            char b[96]; wsprintfA(b, "extras: off %s", nm); logs(b);
            continue;
        }
        for (int h=first[hand_hash(nm)]; h>=0; h=link[h])
            if (!hand_go[h] && streq(nm, HANDS[h].go)) { hand_go[h] = gc_scene_keep(go); hands++; break; }
    }
    char b[48]; wsprintfA(b, "splits: %d hand objects", hands); logs(b);
}

static void fmt_time(char *b, u64 ms) {  // как у таймера игры: 00:25.340
    u32 m = (u32)ms;
    wsprintfA(b, "%02u:%02u.%03u", m / 60000, (m / 1000) % 60, m % 1000);
}

// ---------- время с родного таймера игры (UI_Elements/MainUIElements/TimerGame(L), TextMeshPro) ----------
static void *gt_text, *gt_go;
static void gametimer_scene(void) {
    gt_text = 0;
    if (!ty_TMP || !m_tmp_text) return;
    void *arr = find_all(ty_TMP, 1);
    if (!arr) return;
    u64 n = *(u64 *)((char *)arr + 0x18);
    for (u64 i = 0; i < n; i++) {
        void *t = ((void **)((char *)arr + 0x20))[i];
        if (t && obj_name_is(t, "TimerGame(L)")) { gt_text = gc_scene_keep(t); gt_go = gc_scene_keep(inv(m_comp_go, t, 0)); break; }
    }
    logs(gt_text ? "game timer: found" : "game timer: not found");
}
// разбор «[ч:]мм:сс.ммм» → мс; -1 — нет/не разобрать
static int game_ms(void) {
    if (!gt_text) return -1;
    if (go_active_self && gt_go && !go_active_self(gt_go)) return -1;  // таймер игры выключен в настройках
    void *s = inv(m_tmp_text, gt_text, 0);
    if (!s) return -1;
    int len = *(int *)((char *)s + 0x10);
    unsigned short *c = (unsigned short *)((char *)s + 0x14);
    int parts[4] = {0}, np = 0, frac = 0, fd = 0, in_frac = 0, digits = 0;
    for (int i = 0; i < len; i++) {
        unsigned short ch = c[i];
        if (ch >= '0' && ch <= '9') {
            digits++;
            if (in_frac) { if (fd < 3) { frac = frac * 10 + (ch - '0'); fd++; } }
            else parts[np] = parts[np] * 10 + (ch - '0');
        } else if (ch == ':' && !in_frac) { if (++np > 2) return -1; }
        else if (ch == '.' || ch == ',') in_frac = 1;
        else if (digits) break;  // хвост после числа
    }
    if (!digits) return -1;
    while (fd < 3) { frac *= 10; fd++; }
    int sec = 0;
    for (int i = 0; i <= np; i++) sec = sec * 60 + parts[i];
    return sec * 1000 + frac;
}
static int cur_run_ms(void) { int g = game_ms(); return g >= 0 ? g : (int)(GetTickCount64() - t_start); }

// карточка сплитов слева сверху, под родным таймером игры
#define SPL_X 8.0f
#define SPL_Y 64.0f
#define SPL_W 240.0f
#define SPL_ROW 22.0f
static void splits_add_row(int i);
static void splits_frame(void) {
    if (!go_active_self || t_state != 1 || nspl >= MAXSPL) return;
    if (++poll_tick & 1) return;  // раз в 2 кадра
    for (int h = 0; h < NHANDS; h++) {
        if (!hand_go[h] || hand_taken[h]) continue;
        unsigned char on = go_active_self(hand_go[h]);
        // первый опрос — только запоминаем; дальше — включение объекта = предмет взят (первый раз за ран)
        if (hands_primed && on && !hand_was[h] && !hand_taken[h] && t_state == 1 && nspl < MAXSPL) {
            hand_taken[h] = 1;
            spl[nspl].ms = (u32)cur_run_ms();
            spl[nspl].name = HANDS[h].name;
            char b[80], t[32]; fmt_time(t, spl[nspl].ms); wsprintfA(b, "split %s %s", t, HANDS[h].name); logs(b);
            splits_add_row(nspl);
            nspl++;
        }
        hand_was[h] = on;
    }
    hands_primed = 1;
}

// ---------- сплиты PB по категориям (pb.ini, секция splits.<категория>: n, 1="мс|предмет"…) ----------
__declspec(dllimport) u32 WINAPI GetPrivateProfileStringA(const char *, const char *, const char *, char *, u32, const char *);
#define MAXPBS 24
static int pbs_n;
static u32 pbs_ms[MAXPBS];
static char pbs_name[MAXPBS][32];
static void pbs_load(const char *cat) {
    char sec[96]; wsprintfA(sec, "splits.%s", cat);
    pbs_n = 0;
    int n = (int)GetPrivateProfileIntA(sec, "n", 0, g_pb);
    for (int i = 0; i < n && pbs_n < MAXPBS; i++) {
        char k[8], v[80]; wsprintfA(k, "%d", i + 1);
        GetPrivateProfileStringA(sec, k, "", v, sizeof v, g_pb);
        char *q = v; u32 ms = 0;
        while (*q >= '0' && *q <= '9') ms = ms * 10 + (u32)(*q++ - '0');
        if (*q++ != '|') continue;
        int j = 0; for (; q[j] && j < 31; j++) pbs_name[pbs_n][j] = q[j];
        pbs_name[pbs_n][j] = 0;
        pbs_ms[pbs_n++] = ms;
    }
}
static void pbs_save(const char *cat) {
    char sec[96], k[8], v[80]; wsprintfA(sec, "splits.%s", cat);
    wsprintfA(v, "%d", nspl); WritePrivateProfileStringA(sec, "n", v, g_pb);
    for (int i = 0; i < nspl; i++) { wsprintfA(k, "%d", i + 1); wsprintfA(v, "%u|%s", spl[i].ms, spl[i].name); WritePrivateProfileStringA(sec, k, v, g_pb); }
}
// разница сплита i с PB: k-е вхождение того же предмета (вазы бывают по несколько)
static int pbs_delta(int i, int *d) {
    int occ = 0;
    for (int j = 0; j < i; j++) if (streq(spl[j].name, spl[i].name)) occ++;
    for (int j = 0; j < pbs_n; j++)
        if (streq(pbs_name[j], spl[i].name) && occ-- == 0) { *d = (int)spl[i].ms - (int)pbs_ms[j]; return 1; }
    return 0;
}
static void fmt_delta(char *b, int d) {
    u32 a = (u32)(d < 0 ? -d : d) / 10;
    wsprintfA(b, "%c%u.%02u", d < 0 ? '-' : '+', a / 100, a % 100);
}

// ---------- экран RUN COMPLETE ----------

static const char *DIFF[] = {"Easy", "Normal", "Hard", "Extreme", "Impossible", "Hollow"};  // PlayerPrefs Diff 0..5
static const char *ENDING[] = {"Door", "Car", "Sewer", "Robot"};
static const struct { const char *key, *label; } MODS[] = {
    {"Granny", "Granny"}, {"Grandpa", "Grandpa"}, {"SlendrinaEnemy", "Slendrina"}, {"Arachno", "Arachno"},
    {"Chase", "Chase"}, {"Dark", "Dark"}, {"MoreTraps", "Extra traps"}, {"PoisonTrap", "Poison traps"},
    {"Limping", "Limping"}, {"Holiday", "Holiday"}, {"GrannyWP", "Granny weapon"}, {"LightsHouse", "Lights"},
    {"LavaFrance", "Lava"}, {"GlitchesAndShit", "Glitches"},
};
static const char *diff_name(int d) { return cm_mode == 1 ? "Abyss" : cm_mode == 2 ? "BlindFury" : d >= 0 && d < 6 ? DIFF[d] : "?"; }

#include "pace.h"
static void splits_add_row(int i) {
    if (!hud_alive || !hud_root || !pace_visible) return;
    if(pace_root){pace_draw(i+1);return;}
    if (!spl_bg) {
        spl_bg = img_at(hud_root, 0, 1, SPL_X, SPL_Y, SPL_W, 34, PANEL);
        spl_bg_rt = tr_of(last_go);
        round_img(spl_bg,0);
        void *h = txt_at(hud_root, 0, 1, SPL_X + 14, SPL_Y + 8, SPL_W - 28, 16, 11, 3 /*MiddleLeft*/, 1, "Splits");
        GREY(h);
    }
    char t[32]; fmt_time(t, spl[i].ms);
    float y = SPL_Y + 30 + i * SPL_ROW;
    txt_at(hud_root, 0, 1, SPL_X + 14, y, 70, SPL_ROW, 15, 5 /*MiddleRight*/, 1, t);
    txt_at(hud_root, 0, 1, SPL_X + 98, y, SPL_W - 112, SPL_ROW, 15, 3 /*MiddleLeft*/, 0, spl[i].name);
    if (spl_bg_rt) set_v2(m_size, spl_bg_rt, SPL_W, 30 + (i + 1) * SPL_ROW + 10);
}

static void caption_scene(void) {  // подпись под таймером: категория рана
    if (!hud_caption) return;
    int ver = pref_get("CURVERSION", 8), ext = pref_get("Extras", 0), diff = pref_get("Diff", 0), seed = pref_get("GameSeed", 0);
    char b[96];
    wsprintfA(b, "v1.%d%s  \xc2\xb7  %s  \xc2\xb7  seed %d", ver, ext ? " Extras" : "", diff_name(diff), seed);
    set_text(hud_caption, b);
}

static void run_complete(int ending) {
    int g = game_ms();
    u64 ms = g >= 0 ? (u64)g : t_end - t_start;  // точное время — с таймера игры
    run_final_ms = (int)ms;
    int ver = pref_get("CURVERSION", 8), ext = pref_get("Extras", 0), diff = pref_get("Diff", 0);
    int seed = pref_get("GameSeed", 0), rnd = pref_get("RandomSeed", 0), glitches = pref_get("GlitchesAndShit", 0);
    char t[32], b[256], mods[256];
    fmt_time(t, ms);

    // личный рекорд по категории: версия + extras + сложность + концовка (+ глитчи)
    char cat[64]; wsprintfA(cat, "v1.%d%s_%s_%s%s", ver, ext ? "_extras" : "", diff_name(diff), ENDING[ending & 3], glitches ? "_glitched" : "");
    int old_pb = (int)GetPrivateProfileIntA("pb", cat, 0, g_pb);
    pace_finish(ending,(int)ms,old_pb && old_pb<(int)ms?old_pb:(int)ms);
    int new_pb = !old_pb || (int)ms < old_pb;
    pbs_load(cat);            // сплиты прошлого PB — для графика
    if (new_pb) pbs_save(cat);
    if (new_pb) { char v[16]; wsprintfA(v, "%u", (u32)ms); WritePrivateProfileStringA("pb", cat, v, g_pb); }

    mods[0] = 0;
    for (int i = 0; i < (int)(sizeof MODS / sizeof MODS[0]); i++)
        if (pref_get(MODS[i].key, 0) > 0) { if (mods[0]) scat(mods, ", "); scat(mods, MODS[i].label); }
    if (!mods[0]) scat(mods, "none");
    SYSTIME st; GetLocalTime(&st);

    // история ранов
    {
        HANDLE f = CreateFileA(g_runs, 4 /*FILE_APPEND_DATA*/, 1, 0, 4 /*OPEN_ALWAYS*/, 0x80, 0);
        if (f != (HANDLE)-1) {
            char line[2048];
            wsprintfA(line, "%02u.%02u.%u %02u:%02u  %s  %s  1.%d%s  %s  seed %d%s  attempt %d  mods: %s%s",
                      st.d, st.mo, st.y, st.h, st.mi, t, ENDING[ending & 3], ver, ext ? "+Extras" : "",
                      diff_name(diff), seed, rnd ? " (random)" : "", attempts, mods, new_pb ? "  PB" : "");
            for (int i = 0; i < nspl; i++) {
                char st2[32], e[64]; fmt_time(st2, spl[i].ms);
                wsprintfA(e, "%s %s %s", i ? "," : "  |", st2, spl[i].name); scat(line, e);
            }
            scat(line, "\r\n");
            u32 len = 0, w; while (line[len]) len++;
            WriteFile(f, line, len, &w, 0);
            CloseHandle(f);
        }
    }
    { char lb[160]; wsprintfA(lb, "RUN COMPLETE %s %s cat=%s pb=%d", t, ENDING[ending & 3], cat, new_pb); logs(lb); }

    if (!hud_alive || !hud_root || !cfg("finish", "screen", 1)) return;

    // ---- панель по центру: монохром ----
    float W = 640, P = 28;
    int srows = (nspl + 1) / 2;
    int graph = cfg("finish", "graph", 1), ng = 0, gd[MAXSPL], gi[MAXSPL];
    if (graph) for (int i = 0; i < nspl; i++) if (pbs_delta(i, &gd[ng])) gi[ng++] = i;
    float H = 262 + (nspl ? 40 + srows * 22 : 0) + (ng ? 44 + ng * 20 : 0) + 44;
    float X = -W / 2, Y = -H / 2 - 20;  // левый верх относительно центра (y вниз)
    void *r = hud_root, *x;
#define C 0.5f, 0.5f
    round_img(img_at(r, C, X, Y, W, H, .032f,.032f,.032f,.93f),0);
    img_at(r, C, X, Y, W, 1, 1, 1, 1, 0.14f);

    x = txt_at(r, C, X + P, Y + 22, 300, 16, 12, 3, 1, "RUN COMPLETE"); GREY(x);
    wsprintfA(b, "Session  %d / %d      %02u.%02u.%u  %02u:%02u",pace_finished,pace_started,st.d, st.mo, st.y, st.h, st.mi);
    x = txt_at(r, C, X + W - P - 300, Y + 22, 300, 16, 12, 5, 0, b); GREY(x);

    txt_at(r, C, X + P - 2, Y + 42, 360, 72, 64, 3, 1, t);
    // PB справа
    x = txt_at(r, C, X + W - P - 240, Y + 50, 240, 16, 11, 5, 1, new_pb ? "NEW PERSONAL BEST" : "PERSONAL BEST"); GREY(x);
    {
        char p[32]; fmt_time(p, (u64)(new_pb ? (int)ms : old_pb));
        txt_at(r, C, X + W - P - 240, Y + 68, 240, 28, 24, 5, 1, p);
        if (old_pb) {
            int d = (int)ms - old_pb; u32 ad = (u32)(d < 0 ? -d : d) / 10;
            wsprintfA(b, "%c%u.%02u", d < 0 ? '-' : '+', ad / 100, ad % 100);
        } else wsprintfA(b, "first run in category");
        x = txt_at(r, C, X + W - P - 240, Y + 96, 240, 16, 13, 5, 0, b); GREY(x);
    }
    img_at(r, C, X + P, Y + 128, W - 2 * P, 1, 1, 1, 1, 0.12f);

    // сетка параметров: подпись (серая, мелкая) + значение
    {
        char v[8][96];
        const char *lab[8] = {"ENDING", "VERSION", "DIFFICULTY", "EXTRAS", "SEED", "GLITCHES", "ATTEMPT", "MODIFIERS"};
        wsprintfA(v[0], "%s", ENDING[ending & 3]);
        wsprintfA(v[1], "1.%d", ver);
        wsprintfA(v[2], "%s", diff_name(diff));
        wsprintfA(v[3], "%s", ext ? "On" : "Off");
        wsprintfA(v[4], "%d%s", seed, rnd ? " (random)" : "");
        wsprintfA(v[5], "%s", glitches ? "On" : "Off");
        wsprintfA(v[6], "#%d", attempts);
        wsprintfA(v[7], "%s", mods);
        float cw = (W - 2 * P) / 2;
        for (int i = 0; i < 8; i++) {
            float cx = X + P + (i / 4) * cw, cy = Y + 142 + (i % 4) * 26;
            x = txt_at(r, C, cx, cy, 96, 24, 11, 3, 1, lab[i]); GREY(x);
            txt_at(r, C, cx + 100, cy, cw - 108, 24, 15, 3, 0, v[i]);
        }
    }
    float yy = Y + 250;
    if (nspl) {
        img_at(r, C, X + P, yy, W - 2 * P, 1, 1, 1, 1, 0.12f);
        x = txt_at(r, C, X + P, yy + 12, 200, 16, 11, 3, 1, "Splits"); GREY(x);
        wsprintfA(b, "%d picked up", nspl);
        x = txt_at(r, C, X + W - P - 200, yy + 12, 200, 16, 11, 5, 0, b); GREY(x);
        float cw = (W - 2 * P) / 2;
        for (int i = 0; i < nspl; i++) {
            int col = i / srows, row = i % srows;  // по столбцам
            float cx = X + P + col * cw, cy = yy + 36 + row * 22;
            char st2[32]; fmt_time(st2, spl[i].ms);
            txt_at(r, C, cx, cy, 72, 22, 15, 5, 1, st2);
            txt_at(r, C, cx + 86, cy, cw - 94, 22, 15, 3, 0, spl[i].name);
        }
        yy += 40 + srows * 22;
    }
    // график разниц со сплитами прошлого PB: влево (зелёный) — быстрее, вправо (красный) — медленнее
    if (ng) {
        img_at(r, C, X + P, yy, W - 2 * P, 1, 1, 1, 1, 0.12f);
        x = txt_at(r, C, X + P, yy + 12, 200, 16, 11, 3, 1, "VS PERSONAL BEST"); GREY(x);
        x = txt_at(r, C, X + W - P - 240, yy + 12, 240, 16, 11, 5, 0, "left faster   right slower"); GREY(x);
        float lw = 150, dw = 76, bx = X + P + lw, bw = W - 2 * P - lw - dw, c0 = bx + bw / 2, gy = yy + 36;
        int maxd = 1000;
        for (int k = 0; k < ng; k++) { int a = gd[k] < 0 ? -gd[k] : gd[k]; if (a > maxd) maxd = a; }
        img_at(r, C, c0, gy, 1, ng * 20, 1, 1, 1, 0.30f);
        for (int k = 0; k < ng; k++) {
            float cy = gy + k * 20;
            int d = gd[k], a = d < 0 ? -d : d;
            float len = (bw / 2 - 6) * (float)a / (float)maxd;
            if (len < 2) len = 2;
            txt_at(r, C, X + P, cy, lw - 10, 20, 13, 3, 0, spl[gi[k]].name);
            if (d < 0) img_at(r, C, c0 - len, cy + 5, len, 10, 1, 1, 1, 0.95f);
            else img_at(r, C, c0 + 1, cy + 5, len, 10, .46f,.46f,.46f, 0.95f);
            fmt_delta(b, d);
            x = txt_at(r, C, X + W - P - dw, cy, dw, 20, 13, 5, 1, b);
            if (x) { if (d < 0) set_color(x, 1,1,1, 1); else set_color(x, .72f,.72f,.72f, 1); }
        }
        yy += 44 + ng * 20;
    }
    img_at(r, C, X + P, yy + 8, W - 2 * P, 1, 1, 1, 1, 0.12f);
    {
        char m[96]; m[0] = 0;
        if (stretch_aspect > 0) scat(m, "stretched ");
        if (cfg("boost", "enabled", 0)) scat(m, "fps boost ");
        if (cfg("bright", "exposure", 0) || cfg("bright", "gamma", 0)) scat(m, "bright ");
        wsprintfA(b, "mod: %s", m[0] ? m : "clean");
        x = txt_at(r, C, X + P, yy + 16, 300, 24, 12, 3, 0, b); GREY(x);
    }
    x = txt_at(r, C, X + W - P - 300, yy + 16, 300, 24, 12, 5, 1, "R  NEXT RUN"); GREY(x);
#undef C
}

// ---------- яркость от мода: цветокоррекция пост-обработки игры (как шейдер на весь экран) ----------
// У каждой камеры игры есть PostProcessVolume с профилем; в нём ColorGrading. Игра сама ставит postExposure
// (PostExposureEV_Normal/_HA/_CH), поэтому мы держим СДВИГ поверх её значения: если игра записала новое —
// берём его за основу и снова прибавляем свой сдвиг.
#define MAXCG 16
static struct { void *cg; float *exp_v, *gam_v; } cgs[MAXCG];
static int ncg, cg_tick;
static u64 next_profile_scan;
static float br_exp, br_gam;
// профиль цветокоррекции общий и переживает рестарт (а копии профиля копируют уже осветлённое значение),
// поэтому помним пары «что записали мы → какое было у игры», чтобы не прибавлять сдвиг повторно
#define MAXW 64
static struct { float set, base; } wexp[MAXW], wgam[MAXW];
static int nwexp, nwgam;
static float adj_value(float v, float off, void *tbl_, int *n) {
    struct { float set, base; } *t = tbl_;
    float base = v;
    for (int i = 0; i < *n; i++) if (t[i].set == v) { base = t[i].base; break; }
    float nv = base + off;
    if (nv == v) return v;
    int k = 0;
    for (; k < *n; k++) if (t[k].set == nv) break;
    if (k == *n) { if (*n < MAXW) (*n)++; else k = MAXW - 1; }
    t[k].set = nv; t[k].base = base;
    return nv;
}

static void *obj_field_ptr(void *obj, const char *name) {  // адрес поля объекта (поиск и по родителям)
    if (!obj || !p_fld || !p_fld_off || !p_obj_cls) return 0;
    void *f = p_fld(p_obj_cls(obj), name);
    return f ? (char *)obj + p_fld_off(f) : 0;
}
static void cg_add(void *cg) {
    for (int i = 0; i < ncg; i++) if (cgs[i].cg == cg) return;
    if (ncg >= MAXCG || !gc_scene_keep(cg)) return;
    void **pe = (void **)obj_field_ptr(cg, "postExposure"), **pg = (void **)obj_field_ptr(cg, "gamma");
    void *pexp = pe ? *pe : 0, *pgam = pg ? *pg : 0;
    // Сохраняем и параметры: игра может заменить их в живом профиле,
    // а exp_v/gam_v продолжают указывать внутрь прежних объектов.
    if (pexp && !gc_scene_keep(pexp)) return;
    if (pgam && !gc_scene_keep(pgam)) return;
    void **gm = (void **)obj_field_ptr(cg, "gradingMode");
    int *mode = gm ? (int *)obj_field_ptr(*gm, "value") : 0;
    float *ev = (float *)obj_field_ptr(pexp, "value");
    float *gv = (float *)obj_field_ptr(pgam, "value");  // Vector4: w — общий сдвиг гаммы
    if (!ev && !gv) return;
    // включаем переопределение, иначе значение не применяется
    unsigned char *o;
    if ((o = obj_field_ptr(pexp, "overrideState"))) *o = 1;
    if ((o = obj_field_ptr(pgam, "overrideState"))) *o = 1;
    void **en = (void **)obj_field_ptr(cg, "enabled");
    unsigned char *env = en ? (unsigned char *)obj_field_ptr(*en, "value") : 0;
    char b[128];
    wsprintfA(b, "bright: ColorGrading mode=%d enabled=%d exposure=%d/100", mode ? *mode : -1, env ? *env : -1, ev ? (int)(*ev * 100) : -999);
    logs(b);
    cgs[ncg].cg = cg; cgs[ncg].exp_v = ev; cgs[ncg].gam_v = gv ? gv + 3 : 0;
    ncg++;
}
static void cg_from_profile(void *prof) {
    void **pl = (void **)obj_field_ptr(prof, "settings");
    void *list = pl ? *pl : 0;
    if (!list) return;
    void *arr = *(void **)((char *)list + 0x10);
    int n = *(int *)((char *)list + 0x18);
    for (int i = 0; i < n && arr; i++) {
        void *e = ((void **)((char *)arr + 0x20))[i];
        if (e && x_cls_name && streq(x_cls_name(p_obj_cls(e)), "ColorGrading")) cg_add(e);
    }
}
static void bright_scan(void) {  // профили могут копироваться игрой (volume.profile) — пересобираем иногда
    if (!ty_PPVol) return;
    void *arr = find_all(ty_PPVol, 1);
    if (!arr) return;
    u64 n = *(u64 *)((char *)arr + 0x18);
    for (u64 i = 0; i < n; i++) {
        void *v = ((void **)((char *)arr + 0x20))[i];
        void **sp = (void **)obj_field_ptr(v, "sharedProfile"), **ip = (void **)obj_field_ptr(v, "m_InternalProfile");
        if (sp && *sp) cg_from_profile(*sp);
        if (ip && *ip) cg_from_profile(*ip);
    }
}
// ---------- туман: чёрный, вдали экспозиция его не осветляет — отодвигаем ----------
static float fog_k, fog_set_s = -1e9f, fog_set_e = -1e9f, fog_set_d = -1e9f;
static int fog_tick, fog_logged;
// Shared by the frame handlers. Menu edits invalidate immediately.
static int opt_fog, opt_kd, opt_ku, opt_glow;
static u64 opt_next;
static void refresh_options(u64 now) {
    if (now < opt_next) return;
    opt_fog = cfg("fog", "scale", 100);
    opt_kd = cfg("bright", "key_down", 0xDB);
    opt_ku = cfg("bright", "key_up", 0xDD);
    opt_glow = cfg("floor", "glow", 1) != 0;
    opt_next = now + 1000;
}
static void fog_frame(void) {
    int pct = opt_fog;  // % дальности тумана: 100 — как в игре, 0 — без тумана
    if (pct == 100 || !fog_get || !fog_ge || !fog_se) return;
    if (++fog_tick % 20) return;
    if (!fog_get()) return;
    if (pct <= 0) { if (fog_set) fog_set(0); return; }
    fog_k = pct / 100.0f;
    float s = fog_gs ? fog_gs() : 0, e = fog_ge(), d = fog_gd ? fog_gd() : 0;
    if (!fog_logged) { char b[96]; wsprintfA(b, "fog: mode=%d start=%d end=%d dens=%d/1000", fog_gm ? fog_gm() : -1, (int)s, (int)e, (int)(d * 1000)); logs(b); fog_logged = 1; }
    // если значение не наше — это новое значение игры: берём его за основу
    if (e != fog_set_e) { fog_set_e = e * fog_k; fog_se(fog_set_e); }
    if (fog_ss && s != fog_set_s) { fog_set_s = s * fog_k; fog_ss(fog_set_s); }
    if (fog_sd && d != fog_set_d) { fog_set_d = d / fog_k; fog_sd(fog_set_d); }
}

static void bright_scene(void) {
    fog_set_s = fog_set_e = fog_set_d = -1e9f; fog_logged = 0;
    ncg = 0; cg_tick = 0; next_profile_scan=GetTickCount64()+3000;
    br_exp = cfg("bright", "exposure", 0) / 100.0f;  // в сотых EV: 100 = вдвое светлее
    br_gam = cfg("bright", "gamma", 0) / 100.0f;     // сдвиг гаммы, сотые
    bright_scan();  // ищем всегда: яркость можно менять клавишами прямо в игре
    char b[64]; wsprintfA(b, "bright: %d color gradings", ncg); logs(b);
}
static int br_prev_keys;
static void bright_keys(int focus) {  // [ и ] — темнее/светлее на 0.1 EV, сохраняется в speedrun.ini
    static u64 next_brightness_poll;
    if(frame_now<next_brightness_poll)return;
    next_brightness_poll=frame_now+4;
    int kd = opt_kd, ku = opt_ku;
    int k = focus ? ((GetAsyncKeyState(kd) & 0x8000) ? 1 : 0) | ((GetAsyncKeyState(ku) & 0x8000) ? 2 : 0) : 0;
    int press = k & ~br_prev_keys; br_prev_keys = k;
    if (!press) return;
    int e = (int)(br_exp * 100 + (br_exp >= 0 ? 0.5f : -0.5f)) + ((press & 2) ? 10 : 0) - ((press & 1) ? 10 : 0);
    if (e < -200) e = -200;
    if (e > 1200) e = 1200;
    br_exp = e / 100.0f;
    char v[16]; wsprintfA(v, "%d", e); WritePrivateProfileStringA("bright", "exposure", v, g_ini);
    if (hud_hint) {
        char b[48]; wsprintfA(b, "BRIGHTNESS  %s%d.%02d EV", e < 0 ? "-" : "+", (e < 0 ? -e : e) / 100, (e < 0 ? -e : e) % 100);
        set_text(hud_hint, b);
    }
}
static void bright_frame(int focus) {
    if (!ty_PPVol) return;
    bright_keys(focus);
    if (++cg_tick % 4) return;
    u64 now=frame_now;
    if(now>=next_profile_scan){bright_scan();next_profile_scan=now+(ncg?10000:2000);}
    for (int i = 0; i < ncg; i++) {
        if (cgs[i].exp_v) { float v = *cgs[i].exp_v, nv = adj_value(v, br_exp, wexp, &nwexp); if (nv != v) *cgs[i].exp_v = nv; }
        if (cgs[i].gam_v) { float v = *cgs[i].gam_v, nv = adj_value(v, br_gam, wgam, &nwgam); if (nv != v) *cgs[i].gam_v = nv; }
    }
}

static void *fps_t;
static u64 fps_t0,fps_first;
static int fps_n;
#include "dock.h"
static void fps_scene(void) {
    fps_t = 0;
    dock_scene();
    if(watermark){fps_first=fps_t0;return;}
    int mode = cfg("hud", "fps", -1);  // -1 — авто: только на Windows (под Proton считает DXVK)
    if (mode == 0 || !hud_root) return;
    fps_t = txt_at(hud_root, 0, 1, 8, 4, 160, 20, 14, 3, 1, "FPS");
    fps_first=fps_t0 = GetTickCount64(); fps_n = 0;
}
static void fps_frame(void) {
    if (!fps_t) return;
    fps_n++;
    u64 now = frame_now;
    if (now <= fps_t0 || now - fps_t0 < 500) return;
    static int prev_fps=-1;
    int value=(int)(fps_n*1000/(now-fps_t0));
    if(value!=prev_fps || fps_n==1 || fps_t0==fps_first){
        char b[24];wsprintfA(b,watermark?"%u":"FPS %u",value);set_text(fps_t,b);
        prev_fps=value;
    }
    fps_t0 = now; fps_n = 0;
}

// ---------- точки вызова из speedrun.c ----------
static void extras_scene(void) {  // новая сцена (после hud_create)
    int sw = cfg("stretch", "w", 0), sh = cfg("stretch", "h", 0);
    stretch_aspect = sw > 0 && sh > 0 ? (float)sw / (float)sh : 0;
    opt_next = 0;
    boost_apply();
    scene_objects();
    crosshair_scene();
    stretch_scene();
    boost_cameras();
    caption_scene();
    gametimer_scene();
    run_ms_src = gt_text ? game_ms : 0;
    bright_scene();
    fps_scene();
    pace_build();
}
static void extras_frame(int focus) {
    refresh_options(frame_now);
    stretch_frame();
    crosshair_frame();
    splits_frame();
    pace_frame(focus);
    bright_frame(focus);
    fog_frame();
    fps_frame();
    dock_frame(focus);
    hunt_frame();
}
