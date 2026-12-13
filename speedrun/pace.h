// Pace data lives separately from PB records. Match the exact sequence, including repeats.
static const int route_vals[]={0,1,2,3,4};
static const char *const route_names[]={"Auto","Door","Car","Sewer","Robot"};
typedef struct {
    char key[96],route[16],item[MAXSPL][32];
    int total,category,n,time[MAXSPL],best,gold[MAXSPL+1],sum;
} Pace;
static Pace pace_slots[16],*pace;
static int pace_count,pace_target,pace_visible,pace_full,pace_rows;
static int segments_mode,segments_key;
static int pace_show,pace_focus,pace_button;
static u64 pace_key_at;
static void *pace_root,*pace_label,*pace_goal,*pace_next,*pace_info,*pace_bar,*pace_tile;
static void *pace_name[6],*pace_time[6],*pace_diff[6];
static u64 pace_flash;
static void *pace_txt(int x,int y,int w,int h,int size,int right,int bold,const char *label){
    return txt_at(pace_root,0,1,x,y,w,h,size,right?5:3,bold,label);
}
static void pace_load(void){
    int ver=pref_get("CURVERSION",8),ext=pref_get("Extras",0),diff=pref_get("Diff",0),seed=pref_get("GameSeed",0);
    int glitches=pref_get("GlitchesAndShit",0);
    char base[64],key[96],path[600],cat[80],v[96];
    const char *suffix=glitches?"_glitched":"";
    wsprintfA(base,"v1.%d%s_%s",ver,ext?"_extras":"",diff_name(diff));
    pace_target=cfg("splits","route",0);
    if(pace_target<0 || pace_target>4)pace_target=0;
    wsprintfA(key,"%s%s_%d_%s",base,suffix,seed,route_names[pace_target]);
    for(int i=0;i<pace_count;i++)if(streq(key,pace_slots[i].key)){pace=&pace_slots[i];return;}
    pace=&pace_slots[pace_count<16?pace_count++:15];
    wsprintfA(pace->key,"%s",key);
    pace->n=pace->best=0;
    wsprintfA(path,"%space-v4.ini",g_dir);
    pace->total=GetPrivateProfileIntA(key,"finish",0,path);
    GetPrivateProfileStringA(key,"exit",route_names[pace_target],pace->route,sizeof pace->route,path);
    wsprintfA(cat,"%s_%s%s",base,pace->route,suffix);
    pace->category=GetPrivateProfileIntA("pb",cat,0,g_pb);
    if(pace->category && pace->total<=pace->category && pace->category-pace->total<10)pace->total=pace->category;
    int n=GetPrivateProfileIntA(key,"n",0,path);
    if(n<1||n>MAXSPL||pace->total<=0){pace->total=0;return;}
    for(int i=0;i<n;i++){
        char idx[8];wsprintfA(idx,"%d",i+1);
        GetPrivateProfileStringA(key,idx,"",v,sizeof v,path);
        char *q=v;u32 t=0;
        while(*q>='0'&&*q<='9')t=t*10+(*q++-'0');
        if(*q!='|' || !q[1] || t>(u32)pace->total || (i && t<(u32)pace->time[i-1])){pace->total=0;return;}
        q++;int j=0;
        while(j<31 && q[j]){pace->item[i][j]=q[j];j++;}
        pace->item[i][j]=0;pace->time[i]=t;
    }
    pace->n=n;
    pace->sum=0;
    for(int i=0;i<=n;i++){
        char idx[12];wsprintfA(idx,"g%d",i);
        int part=(i<n?pace->time[i]:pace->total)-(i?pace->time[i-1]:0);
        int g=GetPrivateProfileIntA(key,idx,part,path);
        pace->gold[i]=(g>=0 && g<=part)?g:part;
        pace->sum+=pace->gold[i];
    }
}
static int pace_match(int n){
    if(!pace||!pace->n||n>pace->n)return 0;
    for(int j=0;j<n;j++)if(!streq(spl[j].name,pace->item[j]))return 0;
    return 1;
}
static void pace_build(void){
    pace_root=0;pace_flash=0;pace_show=pace_rows=0;
    pace_visible=cfg("splits","panel",1);pace_full=cfg("splits","live",1);
    pace_load();
    if(!hud_alive||!pace_visible||!pace_full||!m_set_active)return;
    void *bg=img_at(hud_root,0,1,14,66,280,110,PANEL);
    if(!bg)return;
    round_img(bg,0);pace_root=last_go;set_bool(m_set_active,pace_root,0);
    pace_label=pace_txt(14,9,119,20,13,0,1,"");
    pace_goal=pace_txt(132,9,134,20,12,1,0,"");GREY(pace_goal);
    img_at(pace_root,0,1,14,36,252,2,1,1,1,.16f);
    img_at(pace_root,0,1,14,36,1,2,1,1,1,1);pace_bar=tr_of(last_go);
    pace_next=pace_txt(14,44,252,21,14,0,1,"");
    pace_info=pace_txt(14,67,252,18,11,0,0,"");GREY(pace_info);
    pace_tile=img_at(pace_root,0,1,7,90,266,25,1,1,1,0);round_img(pace_tile,1);
    for(int i=0;i<6;i++){
        int y=90+25*i;
        pace_name[i]=pace_txt(14,y,117,25,13,0,0,"");
        pace_time[i]=pace_txt(131,y,72,25,13,1,1,"");
        pace_diff[i]=pace_txt(204,y,62,25,12,1,0,"");
    }
}
static void pace_draw(int n){
    if(!pace_root)return;
    int matched=0;
    while(matched<n && matched<pace->n && streq(spl[matched].name,pace->item[matched]))matched++;
    int match=pace_match(0) && matched==n,rows=pace_focus?0:(n>6?6:n);
    char b[128],t[32],ref[32];
    wsprintfA(b,"%s   %d/%d",pace->route,n,pace->n);
    set_text(pace_label,pace->n?b:"Splits");
    if(segments_mode && pace->n){fmt_time(ref,pace->sum);wsprintfA(b,"SoB   %s",ref);}
    else if(pace->total){fmt_time(ref,pace->total);wsprintfA(b,"Seed best   %s",ref);}
    else wsprintfA(b,"Session   %d / %d",pace_finished,pace_started);
    set_text(pace_goal,b);
    set_v2(m_size,pace_bar,match?252.f*n/pace->n:0,2);
    if(match){
        fmt_time(t,segments_mode?pace->gold[n]:n<pace->n?pace->time[n]:pace->total);
        wsprintfA(b,"Next    %s    %s",n<pace->n?pace->item[n]:"Finish",t);
    }else if(pace->n)wsprintfA(b,"Route changed");
    else wsprintfA(b,"No saved route yet");
    set_text(pace_next,b);
    if(segments_mode && match){
        int remaining=0;
        for(int i=n;i<=pace->n;i++)remaining+=pace->gold[i];
        fmt_time(t,remaining+(n?spl[n-1].ms:0));
        wsprintfA(b,"Segments    Best possible   %s",t);
    }else if(match && n){
        int eta=pace->total+(int)spl[n-1].ms-pace->time[n-1];
        fmt_time(t,eta);fmt_time(ref,pace->category?pace->category:pace->total);
        wsprintfA(b,"Pace  %s      %s  %s",t,pace->category?"PB":"Ref",ref);
    }else if(pace->best){fmt_time(t,pace->best);wsprintfA(b,"Session best   %s",t);}
    else wsprintfA(b,"Session    %d attempts    %d finishes",pace_started,pace_finished);
    set_text(pace_info,b);
    for(int r=0;r<rows;r++){
        int i=n-1-r;
        int elapsed=(int)spl[i].ms;
        if(segments_mode && i)elapsed-=(int)spl[i-1].ms;
        fmt_time(t,elapsed);
        set_text(pace_name[r],spl[i].name);set_text(pace_time[r],t);
        if(i<matched){
            int d=elapsed-(segments_mode?pace->gold[i]:pace->time[i]);
            unsigned a=(d<0?-d:d)+5;
            if(segments_mode && d<0)wsprintfA(b,"GOLD");
            else wsprintfA(b,"%c%u.%02u",d<0?'-':'+',a/1000,(a/10)%100);
        }else wsprintfA(b,"--");
        set_text(pace_diff[r],b);
        float shade=r==0?1.f:.74f;
        set_color(pace_diff[r],shade,shade,shade,1);
    }
    for(int i=rows;i<pace_rows;i++){set_text(pace_name[i],"");set_text(pace_time[i],"");set_text(pace_diff[i],"");}
    pace_rows=rows;
    set_v2(m_size,tr_of(pace_root),280,94+25*rows);
    if(rows){pace_flash=frame_now;set_color(pace_tile,1,1,1,.22f);}
    else {pace_flash=0;set_color(pace_tile,1,1,1,0);}
}
static void pace_frame(int focus){
    if(!pace_root)return;
    int on=t_state==1 && !au_stage && !sc_running;
    if(on!=pace_show){
        pace_show=on;set_bool(m_set_active,pace_root,on);
        if(on)pace_draw(nspl);
    }
    if(!on)return;
    if(frame_now>=pace_key_at){
        pace_key_at=frame_now+8;
        int k=focus && (GetAsyncKeyState(0x73)&0x8000);
        if(k&&!pace_button){pace_focus=!pace_focus;pace_draw(nspl);}
        pace_button=k;
        int seg=focus && (GetAsyncKeyState(0x72)&0x8000);
        if(seg&&!segments_key){segments_mode=!segments_mode;pace_draw(nspl);}
        segments_key=seg;
    }
    if(pace_flash){
        static u64 next;
        if(frame_now<next)return;
        next=frame_now+16;
        float a=ease_out(frame_now-pace_flash,340);
        set_color(pace_tile,1,1,1,.22f-.13f*a);
        if(a>=1)pace_flash=0;
    }
}
static void pace_finish(int ending,int ms,int pb){
    pace_finished++;
    if(!pace||ms<=0)return;
    const char *exit=ENDING[ending&3];
    for(int k=0;k<pace_count;k++){
        Pace *p=&pace_slots[k];
        int i=0,under=0;
        for(int j=0;p->key[j];j++)if(p->key[j]=='_')under=j;
        while(i<under && pace->key[i]==p->key[i])i++;
        if(i!=under || pace->key[i]!='_')continue;
        if(!streq(p->key+under+1,"Auto")&&!streq(p->key+under+1,exit))continue;
        if(!p->best||ms<p->best)p->best=ms;
        if(streq(p->route,exit) && (!p->category||ms<p->category))p->category=ms;
        if(!nspl || spl[nspl-1].ms>(u32)ms)continue;
        int same=streq(p->route,exit) && p->n==nspl;
        for(int j=0;same && j<nspl;j++)same=streq(p->item[j],spl[j].name);
        if(!same && p->total && ms>=p->total)continue;
        p->sum=0;
        for(int j=0;j<=nspl;j++){
            int part=(j==nspl?ms:(int)spl[j].ms)-(j?(int)spl[j-1].ms:0);
            if(!same || part<p->gold[j])p->gold[j]=part;
            p->sum+=p->gold[j];
        }
        if(p->total && ms>=p->total)continue;
        p->category=pb;
        wsprintfA(p->route,"%s",exit);p->total=ms;p->n=nspl;
        for(int j=0;j<nspl;j++){
            p->time[j]=spl[j].ms;
            wsprintfA(p->item[j],"%s",spl[j].name);
        }
    }
}
