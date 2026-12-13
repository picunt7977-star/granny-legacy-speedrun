// Display order is independent of the legacy history order.
static const struct { const char *key, *label; } MODS[] = {
    {"Granny", "Granny"}, {"Grandpa", "Grandpa"}, {"SlendrinaEnemy", "Slendrina"}, {"Arachno", "Arachno"},
    {"Chase", "Chase"}, {"Dark", "Dark"}, {"MoreTraps", "Extra traps"}, {"PoisonTrap", "Poison traps"},
    {"Limping", "Limping"}, {"Holiday", "Holiday"}, {"GrannyWP", "Granny weapon"}, {"LightsHouse", "Lights"},
    {"LavaFrance", "Lava"}, {"GlitchesAndShit", "Glitches"}, {"Extras","Extras"}
};
enum { RUN_GLITCHES=13, RUN_EXTRAS=14, RUN_FLAGS=15 };
static struct {
    int ver,diff,seed,random,flags[RUN_FLAGS];
} run_settings;
static void capture_run_settings(void){
    run_settings.ver=pref_get("CURVERSION",8);
    run_settings.diff=pref_get("Diff",0);
    run_settings.seed=pref_get("GameSeed",0);
    run_settings.random=pref_get("RandomSeed",0);
    for(int i=0;i<RUN_FLAGS;i++)run_settings.flags[i]=pref_get(MODS[i].key,0);
}
