// Подсветка настоящих зон скрипа TriggerCreakNoise.
// Отдельные полупрозрачные меши без коллайдеров лежат у нижней грани триггера;
// родительская иерархия сохраняет выбор зон по сложности игры.
#define FG_MAX 64
static void *fg_type, *fg_meshfilter_type, *fg_renderer_type, *fg_box_type;
static void *fg_material_class, *fg_shader_class;
static const void *fg_getcomp, *fg_getmesh, *fg_setmesh, *fg_setmat;
static const void *fg_shader_find, *fg_material_ctor, *fg_material_color, *fg_hideflags;
static const void *fg_localpos, *fg_localscale, *fg_center, *fg_size;
static t_ic_active fg_beh_fast,fg_col_fast;
static const void *fg_beh_enabled, *fg_col_enabled, *fg_renderer_shadow, *fg_renderer_receive;
static void *fg_fill, *fg_edge;
static struct { void *script, *collider, *root; int shown; } fg_zones[FG_MAX];
static int fg_count, fg_built, fg_ok, fg_tick, fg_prev;

// У Material несколько конструкторов с одним аргументом: выбираем именно Shader.
static const void *fg_shader_constructor(void *ga, void *klass, void *shader_class) {
    void *(*methods)(void *, void **) = (void *(*)(void *, void **))GetProcAddress(ga, "il2cpp_class_get_methods");
    const char *(*name)(const void *) = (const char *(*)(const void *))GetProcAddress(ga, "il2cpp_method_get_name");
    u32 (*nparams)(const void *) = (u32 (*)(const void *))GetProcAddress(ga, "il2cpp_method_get_param_count");
    void *(*param)(const void *, u32) = (void *(*)(const void *, u32))GetProcAddress(ga, "il2cpp_method_get_param");
    void *(*from_type)(void *) = (void *(*)(void *))GetProcAddress(ga, "il2cpp_class_from_type");
    if (!methods || !name || !nparams || !param || !from_type) return 0;
    void *it = 0, *m;
    while ((m = methods(klass, &it)))
        if (streq(name(m), ".ctor") && nparams(m) == 1 && from_type(param(m, 0)) == shader_class) return m;
    return 0;
}

static void floor_glow_init(void *ga, void *dom, void *img) {
    t_asm_open ao = (t_asm_open)GetProcAddress(ga, "il2cpp_domain_assembly_open");
    t_asm_img ai = (t_asm_img)GetProcAddress(ga, "il2cpp_assembly_get_image");
    void *trigger = h_cls(img, "", "TriggerCreakNoise");
    void *mf = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "MeshFilter");
    void *mr = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "MeshRenderer");
    void *renderer = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Renderer");
    void *tr = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Transform");
    void *beh = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Behaviour");
    void *box = find_cls(dom, ao, ai, "UnityEngine.PhysicsModule", "UnityEngine", "BoxCollider");
    void *col = find_cls(dom, ao, ai, "UnityEngine.PhysicsModule", "UnityEngine", "Collider");
    fg_material_class = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Material");
    fg_shader_class = find_cls(dom, ao, ai, "UnityEngine.CoreModule", "UnityEngine", "Shader");
    if (!trigger || !mf || !mr || !renderer || !tr || !beh || !box || !col || !fg_material_class || !fg_shader_class) {
        logs("floor glow: classes unavailable"); return;
    }
    fg_type = h_type_obj(h_class_type(trigger));
    fg_meshfilter_type = h_type_obj(h_class_type(mf));
    fg_renderer_type = h_type_obj(h_class_type(mr));
    fg_box_type = h_type_obj(h_class_type(box));
    fg_getcomp = h_meth(c_GameObject, "GetComponent", 1);
    fg_getmesh = h_meth(mf, "get_sharedMesh", 0);
    fg_setmesh = h_meth(mf, "set_sharedMesh", 1);
    fg_setmat = h_meth(renderer, "set_sharedMaterial", 1);
    fg_renderer_shadow = h_meth(renderer, "set_shadowCastingMode", 1);
    fg_renderer_receive = h_meth(renderer, "set_receiveShadows", 1);
    fg_shader_find = h_meth(fg_shader_class, "Find", 1);
    fg_material_ctor = fg_shader_constructor(ga, fg_material_class, fg_shader_class);
    fg_material_color = h_meth(fg_material_class, "set_color", 1);
    fg_hideflags = h_meth(c_Obj, "set_hideFlags", 1);
    fg_localpos = h_meth(tr, "set_localPosition", 1);
    fg_localscale = h_meth(tr, "set_localScale", 1);
    fg_center = h_meth(box, "get_center", 0);
    fg_size = h_meth(box, "get_size", 0);
    t_icall resolve=(t_icall)GetProcAddress(ga,"il2cpp_resolve_icall");
    if(resolve){
        fg_beh_fast=(t_ic_active)resolve("UnityEngine.Behaviour::get_enabled");
        fg_col_fast=(t_ic_active)resolve("UnityEngine.Collider::get_enabled");
    }
    fg_beh_enabled = h_meth(beh, "get_enabled", 0);
    fg_col_enabled = h_meth(col, "get_enabled", 0);
    fg_ok = fg_type && fg_meshfilter_type && fg_renderer_type && fg_box_type && fg_getcomp &&
        fg_getmesh && fg_setmesh && fg_setmat && fg_shader_find && fg_material_ctor && fg_material_color &&
        fg_localpos && fg_localscale && fg_center && fg_size && fg_beh_enabled && fg_col_enabled;
    logs(fg_ok ? "floor glow: api ready" : "floor glow: api unavailable");
}

static void *fg_component(void *go, void *type) {
    void *a[1] = {type}; return gc_scene_keep(inv(fg_getcomp, go, a));
}
static void fg_vec3(const void *m, void *tr, float x, float y, float z) {
    float v[3] = {x, y, z}; void *a[1] = {v}; inv(m, tr, a);
}
static void *fg_material(void *shader, float alpha) {
    void *mat = gc_permanent_keep(h_obj_new(fg_material_class));
    if (!mat) return 0;
    void *a[1] = {shader}; exc_dummy = 0;
    inv(fg_material_ctor, mat, a);
    if (exc_dummy) return 0;
    // Unlit-шейдер оставляет оранжевое свечение видимым в темноте.
    float color[4] = {1.0f, 0.32f, 0.025f, alpha}; a[0] = color;
    inv(fg_material_color, mat, a);
    if (exc_dummy) return 0;
    // Материалы общие для всех сцен, создаются один раз и не попадают в сейвы.
    if (fg_hideflags) set_int(fg_hideflags, mat, 61 /*HideAndDontSave*/);
    return mat;
}
static int fg_materials(void) {
    if (fg_fill && fg_edge) return 1;
    void *a[1] = {h_str("Sprites/Default")};
    void *shader = gc_permanent_keep(inv(fg_shader_find, 0, a));
    if (!shader) { logs("floor glow: shader unavailable"); return 0; }
    fg_fill = fg_material(shader, 0.12f);
    fg_edge = fg_material(shader, 0.8f);
    if (!fg_fill || !fg_edge) { logs("floor glow: material failed"); return 0; }
    return 1;
}

static int fg_slab(void *parent, void *mesh, void *material,
                   float x, float y, float z, float w, float h, float d) {
    void *go = new_go("CreakGlowMesh");
    if (!go) return 0;
    set_parent(go, parent);
    exc_dummy = 0;
    void *tr = tr_of(go);
    fg_vec3(fg_localpos, tr, x, y, z);
    fg_vec3(fg_localscale, tr, w, h, d);
    void *mf = add_comp(go, fg_meshfilter_type), *mr = add_comp(go, fg_renderer_type);
    if (!mf || !mr) return 0;
    void *a[1] = {mesh}; inv(fg_setmesh, mf, a);
    a[0] = material; inv(fg_setmat, mr, a);
    if (fg_renderer_shadow) set_int(fg_renderer_shadow, mr, 0);
    if (fg_renderer_receive) set_bool(fg_renderer_receive, mr, 0);
    if (exc_dummy) { logs("floor glow: mesh setup failed"); return 0; }
    return 1;
}
static void fg_build(void) {
    if (!fg_ok || !fg_materials()) { fg_built = 1; return; }
    void *arr = find_all(fg_type, 1);
    if (!arr) return;
    u64 n = *(u64 *)((char *)arr + 0x18);
    for (u64 i = 0; i < n && fg_count < FG_MAX; i++) {
        void *script = ((void **)((char *)arr + 0x20))[i];
        if (!script) continue;
        void *parent = inv(m_comp_go, script, 0);
        void *col = fg_component(parent, fg_box_type), *mf = fg_component(parent, fg_meshfilter_type);
        void *mesh = mf ? gc_scene_keep(inv(fg_getmesh, mf, 0)) : 0;
        if (!col || !mesh) continue;
        void *cb = inv(fg_center, col, 0), *sb = inv(fg_size, col, 0);
        if (!cb || !sb) continue;
        float *c = (float *)((char *)cb + 0x10), *s = (float *)((char *)sb + 0x10);
        float cx = c[0], cy = c[1] - s[1] * 0.5f + 0.035f, cz = c[2];
        float w = s[0], d = s[2], bw = w * 0.018f, bd = d * 0.018f;
        void *root = new_go("CreakingFloorGlow");
        if (!root) continue;
        // Никаких коллайдеров, аудио или скриптов игры на отметках нет.
        set_bool(m_set_active, root, 0);
        set_parent(root, parent);
        fg_vec3(fg_localpos, tr_of(root), 0, 0, 0);
        int ok = fg_slab(root, mesh, fg_fill, cx, cy, cz, w, 0.008f, d);
        ok &= fg_slab(root, mesh, fg_edge, cx - (w-bw)*0.5f, cy+0.006f, cz, bw, 0.008f, d);
        ok &= fg_slab(root, mesh, fg_edge, cx + (w-bw)*0.5f, cy+0.006f, cz, bw, 0.008f, d);
        ok &= fg_slab(root, mesh, fg_edge, cx, cy+0.006f, cz-(d-bd)*0.5f, w, 0.008f, bd);
        ok &= fg_slab(root, mesh, fg_edge, cx, cy+0.006f, cz+(d-bd)*0.5f, w, 0.008f, bd);
        if (!ok) continue;
        fg_zones[fg_count].script = gc_scene_keep(script);
        fg_zones[fg_count].collider = col;
        fg_zones[fg_count].root = root;
        fg_zones[fg_count].shown = 0;
        fg_count++;
    }
    fg_built = 1;
    char b[80]; wsprintfA(b, "floor glow: %d zones built", fg_count); logs(b);
}
static void floor_glow_scene(void) {
    fg_count = fg_built = fg_tick = fg_prev = 0;
}
static void floor_glow_frame(void) {
    if (!fg_ok) return;
    int enabled = opt_glow;
    if (!enabled && !fg_prev) return;
    int all = enabled != fg_prev;
    fg_prev = enabled;
    if (enabled && !fg_built) {
        if (fg_tick && !all) { fg_tick = (fg_tick + 1) % 15; return; }
        fg_build();
        all = 1;
    }
    // Same 15-frame cadence per zone, without a burst every 15th frame.
    int first = all ? 0 : fg_tick;
    fg_tick = (fg_tick + 1) % 15;
    for (int i = first; i < fg_count; i += all ? 1 : 15) {
        void *s=fg_zones[i].script,*c=fg_zones[i].collider;
        int show=enabled && s && c &&
            (fg_beh_fast ? fg_beh_fast(s) : obj_bool(fg_beh_enabled,s)) &&
            (fg_col_fast ? fg_col_fast(c) : obj_bool(fg_col_enabled,c));
        if (show == fg_zones[i].shown) continue;
        set_bool(m_set_active, fg_zones[i].root, show);
        fg_zones[i].shown = show;
    }
}
