// HUD внутри игры на Unity UI: Canvas (Screen Space Overlay) с таймером, клавишами и мышью.
// Создаётся заново в каждой сцене (вместе со сценой и умирает), обновляется из Days.Update.
// Подключается в speedrun.c (использует logs, t_state, t_start, t_end, show_vk).

typedef void *(*t_obj_new)(void *);
typedef void *(*t_invoke)(const void *, void *, void **, void **);
typedef void *(*t_get_type)(void *);
typedef void *(*t_type_obj)(void *);
typedef void *(*t_str_new)(const char *);
typedef void *(*t_asm_open)(void *, const char *);
typedef void *(*t_asm_img)(void *);
typedef void *(*t_cls_name)(void *, const char *, const char *);
typedef void *(*t_meth)(void *, const char *, int);

static t_obj_new h_obj_new;
static t_invoke h_invoke;
static t_get_type h_class_type;
static t_type_obj h_type_obj_raw;

// Статические переменные нашей DLL не являются корнями GC IL2CPP.
// Держим сохранённые managed-объекты через GCHandle: типы и шрифт — всю игру,
// компоненты и объекты сцены — до появления нового Days.
static t_gchandle_new h_gc_new;
static void (*h_gc_free)(u32);
typedef struct { void *obj; u32 handle; } GCRef;
static void *scene_index[8192];
static GCRef gc_scene[4096], gc_permanent[64];
static int gc_nscene, gc_npermanent;
static void *gc_keep(void *obj, GCRef *refs, int *count, int capacity) {
    if (!obj || !h_gc_new || !h_gc_free) return 0;
    unsigned ix=0;
    if(refs==gc_scene){
        ix=(unsigned)(((u64)obj>>4)*2654435761u >> 19)&8191;
        while(scene_index[ix]){
            if(scene_index[ix]==obj)return obj;
            ix=(ix+1)&8191;
        }
    } else for (int i = 0; i < *count; i++) if (refs[i].obj == obj) return obj;
    if (*count == capacity) { logs("GC: reference pool full"); return 0; }
    u32 handle = h_gc_new(obj, 1);
    if (!handle) return 0;
    if(refs==gc_scene)scene_index[ix]=obj;
    refs[*count].obj = obj; refs[*count].handle = handle; (*count)++;
    return obj;
}
static void *gc_scene_keep(void *obj) { return gc_keep(obj, gc_scene, &gc_nscene, 4096); }
static void *gc_permanent_keep(void *obj) { return gc_keep(obj, gc_permanent, &gc_npermanent, 64); }
static void gc_scene_reset(void) {
    for (int i = 0; i < gc_nscene; i++) {
        h_gc_free(gc_scene[i].handle);
        gc_scene[i].obj = 0; gc_scene[i].handle = 0;
    }
    for(int i=0;i<8192;i++)((volatile void *volatile *)scene_index)[i]=0;
    gc_nscene = 0;
}
static void *h_type_obj(void *type) { return gc_permanent_keep(h_type_obj_raw(type)); }
static t_str_new h_str;
static t_cls_name h_cls;
static t_meth h_meth;

// классы
static void *c_GameObject, *c_Canvas, *c_Text, *c_Image, *c_Font;
// типы (System.Type) для AddComponent
static void *ty_Canvas, *ty_Text, *ty_Image, *ty_Font;
// методы
static const void *m_go_ctor, *m_add_comp, *m_go_transform, *m_set_parent;
static const void *m_anchor_min, *m_anchor_max, *m_pivot, *m_anch_pos, *m_size;
static const void *m_render_mode, *m_sort_order, *m_builtin, *m_os_font;
static const void *m_set_font, *m_set_text, *m_font_size, *m_align, *m_hover, *m_set_color, *m_raycast, *m_font_style;
static int hud_ok;
// Canvas.renderMode: управляемый сеттер вырезан из игры, зовём icall движка напрямую
typedef void (*t_set_rm)(void *self, int mode);
typedef int (*t_get_rm)(void *self);
static t_set_rm ic_set_rm;
static t_get_rm ic_get_rm;
static const void *m_set_active;

static void *g_font;
// элементы HUD текущей сцены
#define HK 12
static void *hud_timer, *hud_hint, *key_bg[HK], *key_tx[HK], *dot_rt;
static void *last_go;  // GameObject последнего созданного элемента
static int hud_alive;
static void *hud_root;  // корневой GameObject HUD (Canvas) текущей сцены
static int hud_hint_locked;  // подсказку занял сканер
static int hud_prev_keys = -1, hud_prev_state = -1;
static u32 hud_prev_cs = 0xffffffff;

static void *exc_dummy;
static void *inv(const void *m, void *obj, void **args) {
    void *exc = 0;
    if (!m) return 0;
    void *r = h_invoke(m, obj, args, &exc);
    if (exc) { exc_dummy = exc; return 0; }
    return r;
}

static void *find_cls(void *dom, t_asm_open ao, t_asm_img ai, const char *asmname, const char *ns, const char *name) {
    void *a = ao(dom, asmname);
    if (!a) return 0;
    return h_cls(ai(a), ns, name);
}

static void hud_api_init(void *ga, void *dom) {
    h_obj_new = (t_obj_new)GetProcAddress(ga, "il2cpp_object_new");
    h_invoke = (t_invoke)GetProcAddress(ga, "il2cpp_runtime_invoke");
    h_class_type = (t_get_type)GetProcAddress(ga, "il2cpp_class_get_type");
    h_type_obj_raw = (t_type_obj)GetProcAddress(ga, "il2cpp_type_get_object");
    h_gc_new = (t_gchandle_new)GetProcAddress(ga, "il2cpp_gchandle_new");
    h_gc_free = (void (*)(u32))GetProcAddress(ga, "il2cpp_gchandle_free");
    h_str = (t_str_new)GetProcAddress(ga, "il2cpp_string_new");
    h_cls = (t_cls_name)GetProcAddress(ga, "il2cpp_class_from_name");
    h_meth = (t_meth)GetProcAddress(ga, "il2cpp_class_get_method_from_name");
    t_asm_open ao = (t_asm_open)GetProcAddress(ga, "il2cpp_domain_assembly_open");
    t_asm_img ai = (t_asm_img)GetProcAddress(ga, "il2cpp_assembly_get_image");
    if (!h_obj_new || !h_invoke || !h_class_type || !h_type_obj_raw || !h_gc_new || !h_gc_free || !h_str || !ao) { logs("HUD: no il2cpp api"); return; }

    c_GameObject = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "GameObject");
    void *c_Transform = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Transform");
    void *c_Rect = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "RectTransform");
    void *c_Res = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Resources");
    c_Font = find_cls(dom, ao, ai, "UnityEngine.TextRenderingModule", "UnityEngine", "Font");
    c_Canvas = find_cls(dom, ao, ai, "UnityEngine.UIModule", "UnityEngine", "Canvas");
    c_Text = find_cls(dom, ao, ai, "UnityEngine.UI", "UnityEngine.UI", "Text");
    c_Image = find_cls(dom, ao, ai, "UnityEngine.UI", "UnityEngine.UI", "Image");
    void *c_Graphic = find_cls(dom, ao, ai, "UnityEngine.UI", "UnityEngine.UI", "Graphic");
    if (!c_GameObject || !c_Transform || !c_Rect || !c_Res || !c_Font || !c_Canvas || !c_Text || !c_Image || !c_Graphic) {
        char b[160];
        wsprintfA(b, "HUD: classes go=%d tr=%d rt=%d res=%d font=%d canvas=%d text=%d img=%d gr=%d", c_GameObject != 0, c_Transform != 0,
                  c_Rect != 0, c_Res != 0, c_Font != 0, c_Canvas != 0, c_Text != 0, c_Image != 0, c_Graphic != 0);
        logs(b); return;
    }
    ty_Canvas = h_type_obj(h_class_type(c_Canvas));
    ty_Text = h_type_obj(h_class_type(c_Text));
    ty_Image = h_type_obj(h_class_type(c_Image));
    ty_Font = h_type_obj(h_class_type(c_Font));

    m_go_ctor = h_meth(c_GameObject, ".ctor", 1);
    m_add_comp = h_meth(c_GameObject, "AddComponent", 1);
    m_go_transform = h_meth(c_GameObject, "get_transform", 0);
    m_set_parent = h_meth(c_Transform, "SetParent", 2);
    m_anchor_min = h_meth(c_Rect, "set_anchorMin", 1);
    m_anchor_max = h_meth(c_Rect, "set_anchorMax", 1);
    m_pivot = h_meth(c_Rect, "set_pivot", 1);
    m_anch_pos = h_meth(c_Rect, "set_anchoredPosition", 1);
    m_size = h_meth(c_Rect, "set_sizeDelta", 1);
    m_render_mode = h_meth(c_Canvas, "set_renderMode", 1);
    m_set_active = h_meth(c_GameObject, "SetActive", 1);
    {
        typedef void *(*t_ric)(const char *);
        t_ric ric = (t_ric)GetProcAddress(ga, "il2cpp_resolve_icall");
        if (ric) {
            ic_set_rm = (t_set_rm)ric("UnityEngine.Canvas::set_renderMode");
            ic_get_rm = (t_get_rm)ric("UnityEngine.Canvas::get_renderMode");
        }
    }
    m_sort_order = h_meth(c_Canvas, "set_sortingOrder", 1);
    m_builtin = h_meth(c_Res, "GetBuiltinResource", 2);
    m_os_font = h_meth(c_Font, "CreateDynamicFontFromOSFont", 2);
    m_set_font = h_meth(c_Text, "set_font", 1);
    m_set_text = h_meth(c_Text, "set_text", 1);
    m_font_size = h_meth(c_Text, "set_fontSize", 1);
    m_align = h_meth(c_Text, "set_alignment", 1);
    m_hover = h_meth(c_Text, "set_horizontalOverflow", 1);
    m_font_style = h_meth(c_Text, "set_fontStyle", 1);
    m_set_color = h_meth(c_Graphic, "set_color", 1);
    m_raycast = h_meth(c_Graphic, "set_raycastTarget", 1);
    hud_ok = m_go_ctor && m_add_comp && m_go_transform && m_set_parent && m_anch_pos && m_size && c_Canvas &&
             m_set_text && m_set_color && m_set_font;
    char b[200];
    wsprintfA(b, "HUD api: ok=%d ctor=%d add=%d parent=%d pos=%d canvas=%d text=%d color=%d font=%d builtin=%d", hud_ok,
              m_go_ctor != 0, m_add_comp != 0, m_set_parent != 0, m_anch_pos != 0, c_Canvas != 0, m_set_text != 0,
              m_set_color != 0, m_set_font != 0, m_builtin != 0);
    logs(b);
}

// ---------- примитивы ----------
static void *new_go(const char *name) {
    void *go = gc_scene_keep(h_obj_new(c_GameObject));
    if (!go) return 0;
    void *a[1] = {h_str(name)};
    inv(m_go_ctor, go, a);
    return go;
}
static void *add_comp(void *go, void *type) { void *a[1] = {type}; return gc_scene_keep(inv(m_add_comp, go, a)); }
static void *tr_of(void *go) { return gc_scene_keep(inv(m_go_transform, go, 0)); }
static void set_parent(void *child_go, void *parent_go) {
    unsigned char f = 0;
    void *a[2] = {tr_of(parent_go), &f};
    inv(m_set_parent, tr_of(child_go), a);
}
static void set_v2(const void *m, void *rt, float x, float y) { float v[2] = {x, y}; void *a[1] = {v}; inv(m, rt, a); }
static void set_int(const void *m, void *obj, int v) { void *a[1] = {&v}; inv(m, obj, a); }
static void set_bool(const void *m, void *obj, int v) { unsigned char b = (unsigned char)v; void *a[1] = {&b}; inv(m, obj, a); }
static void set_color(void *g, float r, float gg, float b, float al) { float c[4] = {r, gg, b, al}; void *a[1] = {c}; inv(m_set_color, g, a); }
static void set_text(void *t, const char *s) { void *a[1] = {h_str(s)}; inv(m_set_text, t, a); }

// (ax, ay) — якорь, (x, y) — смещение левого верхнего угла элемента.
static void place_at(void *go, float ax, float ay, float x, float y, float w, float h) {
    void *rt = tr_of(go);
    if (m_anchor_min) set_v2(m_anchor_min, rt, ax, ay);
    if (m_anchor_max) set_v2(m_anchor_max, rt, ax, ay);
    if (m_pivot) set_v2(m_pivot, rt, 0, 1);
    set_v2(m_anch_pos, rt, x, -y);
    set_v2(m_size, rt, w, h);
}
static void place(void *go,float x,float y,float w,float h){place_at(go,1,1,x,y,w,h);}

#include "skin.h"
static void *anchored_image(void *parent, const char *name, float ax,float ay, float x, float y, float w, float h, float r, float g, float b, float a) {
    void *go = new_go(name);
    last_go = go;
    void *img = add_comp(go, ty_Image);
    set_parent(go, parent);
    place_at(go,ax,ay,x,y,w,h);
    if (img) { set_color(img, r, g, b, a); if (m_raycast) set_bool(m_raycast, img, 0); }
    return img;
}

static void *anchored_text(void *parent, const char *name, float ax,float ay, float x, float y, float w, float h, int size, int align, int bold, const char *s) {
    void *go = new_go(name);
    void *t = add_comp(go, ty_Text);
    set_parent(go, parent);
    place_at(go,ax,ay,x,y,w,h);
    if (!t) return 0;
    if (g_font) { void *a[1] = {g_font}; inv(m_set_font, t, a); }
    if (m_font_size) set_int(m_font_size, t, size);
    if (m_align) set_int(m_align, t, align);           // TextAnchor
    if (m_hover) set_int(m_hover, t, 1);               // HorizontalWrapMode.Overflow
    if (bold && m_font_style) set_int(m_font_style, t, 1);
    if (m_raycast) set_bool(m_raycast, t, 0);
    set_color(t, 0.92f, 0.92f, 0.92f, 1);
    set_text(t, s);
    return t;
}

static void *make_image(void *parent,const char *name,float x,float y,float w,float h,float r,float g,float b,float a){
    return anchored_image(parent,name,1,1,x,y,w,h,r,g,b,a);
}
static void *make_text(void *parent,const char *name,float x,float y,float w,float h,int size,int align,int bold,const char *s){
    return anchored_text(parent,name,1,1,x,y,w,h,size,align,bold,s);
}

static void load_font(void) {
    if (g_font) return;
    if (m_builtin) {
        void *a[2] = {ty_Font, h_str("LegacyRuntime.ttf")};
        g_font = inv(m_builtin, 0, a);
        if (!g_font) { a[1] = h_str("Arial.ttf"); g_font = inv(m_builtin, 0, a); }
    }
    if (!g_font && m_os_font) {
        int sz = 32;
        void *a[2] = {h_str("Arial"), &sz};
        g_font = inv(m_os_font, 0, a);
    }
    g_font = gc_permanent_keep(g_font);
    logs(g_font ? "HUD: font ok" : "HUD: font NOT found");
}

// ---------- общие помощники раскладки ----------
// «клавиша»: рамка 1px + заливка; возвращает заливку, рамку кладёт в *bd
static void *make_cap(void *parent, float x, float y, float w, float h, void **bd) {
    void *f = make_image(parent,"key",x,y,w,h,.145f,.145f,.145f,.91f);
    round_img(f,1);
    if(bd)*bd=0;
    return f;
}

// раскладка клавиш: индекс в show_vk, колонка, строка, ширина (в клетках), подпись
static const struct { int idx; float col, row, w; const char *label; } KL[] = {
    {0, 1, 0, 1, "W"}, {1, 0, 1, 1, "A"}, {2, 1, 1, 1, "S"}, {3, 2, 1, 1, "D"},
    {7, 3, 0, 1, "E"}, {8, 3, 1, 1, "F"}, {4, 0, 2, 2, "SHIFT"}, {5, 2, 2, 1, "C"}, {6, 0, 3, 4, "SPACE"},
};
#define PANEL .032f,.032f,.032f,.83f
#define ACCENT 1.f,1.f,1.f
#define CELL 27.0f
#define STEP 32.0f
#define CARD_W 242.0f
#define CARD_X (-14.0f - CARD_W)      // левый край карточек от правого края экрана
#define CARD_Y 14.0f
#define TIMER_H 83.0f
#define INPUT_Y (CARD_Y + TIMER_H + 8)
#define KX (CARD_X + 14)
#define KY (INPUT_Y + 14)
#define MX (KX + 4 * STEP - 6 + 18)   // блок мыши справа от клавиш
#define MW (CARD_X + CARD_W - 14 - MX)
#define PAD_Y (KY + STEP)
#define PAD_H (4 * STEP - 6 - STEP)

static void *key_bd[HK], *hud_caption;
static int inp_mode = 1, inp_fade = 1;  // [hud] input: 1 — полный, 2 — компактный, 0 — нет; fade — затухание отпущенных клавиш
static u64 rel_t[HK],intro_at;
static void *hud_intro;
static unsigned release_mask;

static float mouse_fx, mouse_fy;
static int macc_x, macc_y;
static void hud_create(void) {
    mouse_fx = mouse_fy = 0;
    macc_x = macc_y = 0;
    hud_alive = 0;
    release_mask=0;hud_intro=0;
    if (!hud_ok) return;
    skin_prepare();
    load_font();
    void *root = new_go("SpeedrunHUD");
    hud_root = 0;
    void *cv = add_comp(root, ty_Canvas);
    if (!cv) { logs("HUD: canvas fail"); return; }
    // 0 = ScreenSpaceOverlay (поверх экрана); по умолчанию Canvas из кода — WorldSpace, т.е. простыня посреди мира
    if (m_render_mode) set_int(m_render_mode, cv, 0);
    else if (ic_set_rm) ic_set_rm(cv, 0);
    int rm = ic_get_rm ? ic_get_rm(cv) : -1;
    if (rm != 0) {  // не удалось — прячем, чтобы не висело в мире
        if (m_set_active) set_bool(m_set_active, root, 0);
        logs("HUD: cannot switch to overlay, hidden");
        return;
    }
    if (m_sort_order) set_int(m_sort_order, cv, 32000);
    for (int i = 0; i < HK; i++) key_bg[i] = key_bd[i] = key_tx[i] = 0;

    // карточка таймера
    round_img(make_image(root,"timer panel",CARD_X,CARD_Y,CARD_W,TIMER_H,PANEL),0);
    hud_caption=make_text(root,"category",CARD_X+13,CARD_Y+6,CARD_W-26,15,11,3,0,"");
    if(hud_caption)set_color(hud_caption,ACCENT,1);
    // Keep frequent timer geometry rebuilds off the static canvas.
    void *layer=new_go("LiveTime");
    if(layer && add_comp(layer,ty_Canvas)){
        set_parent(layer,root);
        place(layer,CARD_X,CARD_Y,CARD_W,TIMER_H);
        hud_timer=make_text(layer,"time",12-CARD_W,19,CARD_W-24,42,34,3,1,"00:00.000");
    }else hud_timer=make_text(root,"time",CARD_X+12,CARD_Y+19,CARD_W-24,42,34,3,1,"00:00.000");
    hud_hint=make_text(root,"status",CARD_X+14,CARD_Y+59,CARD_W-28,18,11,3,0,"");
    if(hud_hint)set_color(hud_hint,.73f,.73f,.73f,1);

    // карточка ввода: клавиши (+ мышь)
    inp_mode = cfg("hud", "input", 1); inp_fade = cfg("hud", "fade", 1);
    dot_rt = 0;
    for (int i = 0; i < HK; i++) rel_t[i] = 0;
    if (inp_mode) {
        float cw = inp_mode == 2 ? 4 * STEP - 6 + 28 : CARD_W;
        float cx = CARD_X + CARD_W - cw;   // карточка прижата к правому краю
        float kx = cx + 14;
        round_img(make_image(root, "card", cx, INPUT_Y, cw, 4 * STEP - 6 + 28, PANEL),0);
        for (int i = 0; i < (int)(sizeof KL / sizeof KL[0]); i++) {
            float x = kx + KL[i].col * STEP, y = KY + KL[i].row * STEP, w = KL[i].w * STEP - (STEP - CELL);
            int k = KL[i].idx;
            key_bg[k] = make_cap(root, x, y, w, CELL, &key_bd[k]);
            key_tx[k] = make_text(root, "ktx", x, y, w, CELL, KL[i].w > 1 ? 11 : 14, 4 /*MiddleCenter*/, 1, KL[i].label);
            if (key_tx[k]) set_color(key_tx[k], 0.85f, 0.85f, 0.85f, 1);
        }
        if (inp_mode == 2) {  // компактно: кнопки мыши L и R в свободной клетке справа от C
            float hw = (CELL - 2) / 2, x = kx + 3 * STEP, y = KY + 2 * STEP;
            const struct { int idx; float x; const char *l; } MB[] = {{9, x, "L"}, {10, x + hw + 2, "R"}};
            for (int i = 0; i < 2; i++) {
                int k = MB[i].idx;
                key_bg[k] = make_cap(root, MB[i].x, y, hw, CELL, &key_bd[k]);
                key_tx[k] = make_text(root, "mtx", MB[i].x, y, hw, CELL, 10, 4, 1, MB[i].l);
                if (key_tx[k]) set_color(key_tx[k], 0.85f, 0.85f, 0.85f, 1);
            }
        } else {  // мышь: кнопки L | M | R и поле движения
            float bw = (MW - 4 * 2 - 12) / 2;
            const struct { int idx; float x, w; const char *l; } MB[] = {
                {9, MX, bw, "L"}, {11, MX + bw + 4, 12, ""}, {10, MX + bw + 4 + 12 + 4, bw, "R"}};
            for (int i = 0; i < 3; i++) {
                int k = MB[i].idx;
                key_bg[k] = make_cap(root, MB[i].x, KY, MB[i].w, CELL, &key_bd[k]);
                key_tx[k] = make_text(root, "mtx", MB[i].x, KY, MB[i].w, CELL, 12, 4, 1, MB[i].l);
                if (key_tx[k]) set_color(key_tx[k], 0.85f, 0.85f, 0.85f, 1);
            }
            make_cap(root, MX, PAD_Y, MW, PAD_H, 0);
            make_image(root, "padh", MX + 1, PAD_Y + PAD_H / 2, MW - 2, 1, 1, 1, 1, 0.10f);
            make_image(root, "padv", MX + MW / 2, PAD_Y + 1, 1, PAD_H - 2, 1, 1, 1, 0.10f);
            make_image(root, "dot", MX + MW / 2 - 4, PAD_Y + PAD_H / 2 - 4, 8, 8, ACCENT, 0.95f);
            dot_rt = tr_of(last_go);
        }
    }
    hud_prev_keys = -1; hud_prev_state = -1; hud_prev_cs = 0xffffffff;
    hud_root = root;
    hud_intro=skin_group?add_comp(root,skin_group):0;
    intro_at=GetTickCount64();
    hud_alive = 1;
    logs("HUD created");
}

static void key_paint(int i, float a) {
    float grey=.145f+.855f*a; set_color(key_bg[i],grey,grey,grey,.91f+.09f*a);

    if (key_tx[i]) { float t = 0.85f - 0.81f * a; set_color(key_tx[i], t, t, t, 1); }
}

static void hud_update(int keys, int mdx, int mdy) {
    if (!hud_alive) return;
    // таймер: время берём с родного таймера игры (как слева сверху), иначе — свой отсчёт
    u64 now = frame_now;
    // текст/точку мыши обновляем не чаще ~60 раз в секунду: на 200+ FPS каждое обновление = пересборка Canvas и мусор для GC
    static u64 hud_last;
    int tick = now - hud_last >= 16 || (!hud_hint_locked && t_state != hud_prev_state);
    if (tick) hud_last = now;
    if(tick && hud_intro){
        float a=ease_out(now-intro_at,210);
        fade_group(hud_intro,.18f+.82f*a);
        if(a>=1)hud_intro=0;
    }
    int g = (tick && t_state == 1 && run_ms_src) ? run_ms_src() : -1;
    u64 ms = t_state == 1 ? (g >= 0 ? (u64)g : now - t_start) : t_state == 2 ? (run_final_ms >= 0 ? (u64)run_final_ms : t_end - t_start) : 0;
    u32 ims = (u32)ms;
    if (tick && (ims != hud_prev_cs || t_state != hud_prev_state)) {
        char b[32];
        wsprintfA(b, "%02u:%02u.%03u", ims / 60000, (ims / 1000) % 60, ims % 1000);
        void *args[1] = {h_str(b)};
        inv(m_set_text, hud_timer, args);

        hud_prev_cs = ims;
    }
    if (t_state != hud_prev_state && !hud_hint_locked) {
        if (t_state == 0) { set_color(hud_timer, .85f,.85f,.85f,1); set_text(hud_hint, "Space  ·  Skip       R  ·  Restart"); }
        else if (t_state == 1) { char label[48]; wsprintfA(label,"Attempt  #%d     ·     %d finished",pace_started,pace_finished); set_color(hud_timer,1,1,1,1); set_text(hud_hint,label); }
        else { set_color(hud_timer, ACCENT, 1); set_text(hud_hint, "Finished"); }
        hud_prev_state = t_state;
    }
    // клавиши: нажата — белая, отпущена — тёмная с тонкой рамкой (с затуханием — гаснет за ~0.25 с)
    if (keys != hud_prev_keys) {
        for (int i = 0; i < HK; i++) {
            if (!key_bg[i]) continue;
            int on = (keys >> i) & 1, was = hud_prev_keys >= 0 ? (hud_prev_keys >> i) & 1 : -1;
            if (on == was) continue;
            if (on) { release_mask&=~(1u<<i); rel_t[i] = 0; key_paint(i, 1); }
            else if (inp_fade && was == 1) { rel_t[i]=now; release_mask|=1u<<i; }
            else key_paint(i, 0);
        }
        hud_prev_keys = keys;
    }
    if (tick && release_mask) {
        for (int i = 0; i < HK; i++) {
            if (!(release_mask&(1u<<i)) || !key_bg[i]) continue;
            u64 dt = now - rel_t[i];
            if(dt>=240){ key_paint(i,0);release_mask&=~(1u<<i);rel_t[i]=0; }
            else {float t=(float)dt/240;key_paint(i,1-t*t*(3-2*t));}
        }
    }
    // мышь: точка отклоняется по движению и плавно возвращается в центр
    if (!dot_rt) return;
    if (!mdx && !mdy && !macc_x && !macc_y && !mouse_fx && !mouse_fy) return;
    macc_x += mdx; macc_y += mdy;
    if (!tick) return;
    mdx = macc_x; mdy = macc_y; macc_x = macc_y = 0;
    float tx = mdx / 100.0f * 9.0f, ty = mdy / 100.0f * 9.0f;
    float limx = MW / 2 - 6, limy = PAD_H / 2 - 6;
    if (tx > limx) tx = limx;
    if (tx < -limx) tx = -limx;
    if (ty > limy) ty = limy;
    if (ty < -limy) ty = -limy;
    mouse_fx += (tx - mouse_fx) * 0.35f; mouse_fy += (ty - mouse_fy) * 0.35f;
    if (!mdx && mouse_fx > -0.01f && mouse_fx < 0.01f) mouse_fx = 0;
    if (!mdy && mouse_fy > -0.01f && mouse_fy < 0.01f) mouse_fy = 0;
    set_v2(m_anch_pos, dot_rt, MX + MW / 2 - 4 + mouse_fx, -(PAD_Y + PAD_H / 2 - 4 - mouse_fy));
}
