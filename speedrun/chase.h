// Use the game's own clip on a separate source only when its music channel is silent.
static void *hunt_original, *hunt_backup;
static const void *hunt_clip, *hunt_set_clip, *hunt_loop, *hunt_gain, *hunt_get_gain, *hunt_stop;
static int hunt_running, hunt_pending, hunt_level, hunt_target;
static u64 hunt_check, hunt_since, hunt_seen;
static void hunt_reset(void) {
    hunt_original=hunt_backup=0;
    hunt_running=hunt_pending=hunt_level=hunt_target=0;
    hunt_check=hunt_since=hunt_seen=0;
}
static void hunt_bind(void *go) {
    if (!hunt_clip || !hunt_set_clip || !hunt_loop || !hunt_gain || !hunt_get_gain || !hunt_stop || !hud_ok) return;
    void *args[1]={alert_type};
    hunt_original=gc_scene_keep(inv(alert_get,go,args));
    if (!hunt_original) return;
    void *clip=inv(hunt_clip,hunt_original,0);
    if (!clip) return;
    void *root=new_go("SpeedrunChase");
    if (!root) return;
    hunt_backup=add_comp(root,alert_type);
    if (!hunt_backup) return;
    args[0]=clip; inv(hunt_set_clip,hunt_backup,args);
    set_bool(hunt_loop,hunt_backup,1);
    logs("chase: GrannyHuntMusic fallback ready");
}
static void hunt_signal(int active,u64 now) {
    if (!active) { hunt_pending=0; return; }
    if (!hunt_pending) { hunt_pending=1; hunt_since=now; }
    hunt_seen=now;
}
static void hunt_frame(void) {
    if (!hunt_backup || (!hunt_pending && !hunt_running)) return;
    u64 now=GetTickCount64();
    if (now<hunt_check) return;
    hunt_check=now+80;
    if (now-hunt_seen>500 || t_state!=1) hunt_pending=0;
    int need=hunt_pending && now-hunt_since>=320;
    if (need && obj_bool(alert_playing,hunt_original)) {
        void *v=inv(hunt_get_gain,hunt_original,0);
        if (!v || *(float *)((char *)v+0x10)>.01f) need=0;
    }
    int level=need ? hunt_target : 0;
    if (level!=hunt_level) {
        hunt_level+=level>hunt_level ? 5 : -5;
        if (hunt_level<0) hunt_level=0;
        if (hunt_level>hunt_target) hunt_level=hunt_target;
        float gain=hunt_level*.01f;
        void *args[1]={&gain}; inv(hunt_gain,hunt_backup,args);
    }
    if (need && !hunt_running) {
        inv(alert_play,hunt_backup,0); hunt_running=1;
        logs("chase: fallback started");
    } else if (!need && !hunt_level && hunt_running) {
        inv(hunt_stop,hunt_backup,0); hunt_running=0;
    }
}
