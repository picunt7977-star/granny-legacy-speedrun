// Fixed pool of six rows. All comparisons refer to the records before this finish.
#define FIN_ROWS 6
#define FIN_SETUP 106
static struct {
    void *root,*rt,*group,*page_label;
    void *name[FIN_ROWS],*time[FIN_ROWS],*part[FIN_ROWS],*delta[FIN_ROWS],*bar[FIN_ROWS];
    int page,pages,held,graph,scale,delta_ms[MAXSPL],valid[MAXSPL],gold[MAXSPL+1];
    u64 entered,next;
    float top;
} fin;

static void finish_compare(int ending,int ms) {
    for(int i=0;i<=nspl;i++)fin.gold[i]=0;
    if(!nspl || !pace_match(nspl) || pace->n!=nspl ||
       !streq(pace->route,ENDING[ending&3]) || (u32)ms<spl[nspl-1].ms)return;
    for(int i=0;i<=nspl;i++){
        int part=(i==nspl?ms:(int)spl[i].ms)-(i?(int)spl[i-1].ms:0);
        fin.gold[i]=part<pace->gold[i];
    }
}
static void *fin_text(int x,int y,int w,int h,int size,int align,int bold,const char *label,int muted){
    void *t=txt_at(fin.root,0,1,x,y,w,h,size,align,bold,label);
    if(muted)GREY(t);
    return t;
}
static void fin_line(int y){
    img_at(fin.root,0,1,22,y,516,1,1,1,1,.14f);
}
static void finish_settings(const int *flags){
    static const int order[RUN_FLAGS]={0,10,1,2,3, RUN_GLITCHES,RUN_EXTRAS,4,8,9, 5,11,6,7,12};
    for(int i=0;i<RUN_FLAGS;i++){
        int id=order[i],v=flags[id],x=22+178*(i/5),y=141+19*(i%5);
        char value[24];
        if(v>1)wsprintfA(value,"#%d",v);
        fin_text(x,y,116,19,12,3,0,MODS[id].label,1);
        fin_text(x+116,y,44,19,11,5,1,v>1?value:v==1?"ON":v==0?"OFF":"--",v==0);
    }
    for(int i=0;i<2;i++)img_at(fin.root,0,1,191+178*i,145,1,86,1,1,1,.12f);
    fin_line(135+FIN_SETUP);
}
static void finish_page(void){
    char label[96],v[32];
    int rows=nspl>FIN_ROWS?FIN_ROWS:nspl;
    if(fin.pages>1)wsprintfA(label,"F2   %d / %d",fin.page+1,fin.pages);
    else wsprintfA(label,"%d splits",nspl);
    set_text(fin.page_label,label);
    for(int r=0;r<rows;r++){
        int i=fin.page*FIN_ROWS+r,ok=i<nspl;
        if(ok)wsprintfA(label,"%02d    %s%s",i+1,spl[i].name,fin.gold[i]?"   *":"");
        set_text(fin.name[r],ok?label:"");
        if(ok)fmt_time(v,spl[i].ms);
        set_text(fin.time[r],ok?v:"");
        if(ok)fmt_time(v,spl[i].ms-(i?spl[i-1].ms:0));
        set_text(fin.part[r],ok?v:"");
        if(!fin.graph)continue;
        int valid=ok && fin.valid[i],d=valid?fin.delta_ms[i]:0;
        if(valid)fmt_delta(v,d);
        set_text(fin.delta[r],valid?v:ok?"--":"");
        float len=54.f*(d<0?-d:d)/fin.scale;
        if(d && len<2)len=2;
        set_v2(m_size,fin.bar[r],len,5);
        set_v2(m_anch_pos,fin.bar[r],d<0?398-len:400,-(FIN_SETUP+205+24*r));
    }
}
static void finish_card(int ms,int old_pb,int ending,int ver,int ext,int diff,int seed,int rnd,
                        const int *flags,const SYSTIME *st){
    int rows=nspl>FIN_ROWS?FIN_ROWS:nspl;
    fin.page=0;fin.pages=nspl?(nspl+FIN_ROWS-1)/FIN_ROWS:1;
    fin.graph=cfg("finish","graph",1) && old_pb && nspl;
    fin.scale=250;
    int golds=fin.gold[nspl];
    for(int i=0;i<nspl;i++){
        golds+=fin.gold[i];
        fin.valid[i]=fin.graph && pbs_delta(i,&fin.delta_ms[i]);
        if(fin.valid[i]){
            int d=fin.delta_ms[i],a=d<0?-d:d;
            if(a>fin.scale)fin.scale=a;
        }
    }
    int foot=FIN_SETUP+199+24*rows;
    int height=foot+66;
    fin.top=-height*.5f+78;
    void *bg=img_at(hud_root,.5f,.5f,-280,fin.top,560,height,.026f,.026f,.026f,.94f);
    if(!bg)return;
    fin.root=last_go;fin.rt=tr_of(fin.root);round_img(bg,0);
    fin.group=skin_group?add_comp(fin.root,skin_group):0;
    char b[256],t[32],d[32];
    int pb=!old_pb || ms<old_pb;
    void *pill=img_at(fin.root,0,1,22,17,114,24,1,1,1,pb?1:.13f);
    round_img(pill,1);
    void *badge=fin_text(22,17,114,24,11,4,1,!old_pb?"FIRST FINISH":pb?"PERSONAL BEST":"RUN COMPLETE",0);
    if(pb && badge)set_color(badge,.045f,.045f,.045f,1);
    wsprintfA(b,"%s    /    %s    /    1.%d%s",ENDING[ending&3],diff_name(diff),ver,ext?" + Extras":"");
    fin_text(148,17,390,24,14,5,1,b,0);
    fmt_time(t,ms);
    fin_text(19,43,323,66,54,3,1,t,0);
    if(old_pb){
        fmt_time(t,old_pb);wsprintfA(b,"Previous PB   %s",t);
        fmt_delta(d,ms-old_pb);
    }else{wsprintfA(b,"Personal best");fmt_time(d,ms);}
    fin_text(334,52,204,18,12,5,0,b,1);
    fin_text(334,71,204,30,23,5,1,d,0);
    wsprintfA(b,"Seed  %d%s     /     Attempt  #%d",seed,rnd?" (random)":" (fixed)",attempts);
    fin_text(22,111,345,20,13,3,0,b,1);
    wsprintfA(b,"Session   %d / %d",pace_finished,pace_started);
    fin_text(371,111,167,20,13,5,0,b,1);
    fin_line(135);
    finish_settings(flags);
    fin.page_label=fin_text(22,FIN_SETUP+150,155,20,12,3,1,"",0);
    fin_text(177,FIN_SETUP+150,80,20,11,5,1,"SPLIT",1);
    fin_text(259,FIN_SETUP+150,80,20,11,5,1,"SEGMENT",1);
    if(fin.graph){
        fin_text(350,FIN_SETUP+150,188,20,11,5,1,"FASTER    /    SLOWER       VS PB",1);
        img_at(fin.root,0,1,399,FIN_SETUP+196,1,rows*24,1,1,1,.24f);
    }
    int tail=ms-(nspl?(int)spl[nspl-1].ms:0);
    wsprintfA(b,"Finish%s",fin.gold[nspl]?"   *":"");
    round_img(img_at(fin.root,0,1,14,FIN_SETUP+172,532,23,1,1,1,.09f),1);
    fin_text(22,FIN_SETUP+172,145,23,13,3,1,b,0);
    fmt_time(t,ms);fin_text(177,FIN_SETUP+172,80,23,13,5,1,t,0);
    if(tail>=0)fmt_time(t,tail);
    fin_text(259,FIN_SETUP+172,80,23,13,5,0,tail>=0?t:"--",0);
    if(fin.graph)fin_text(450,FIN_SETUP+172,88,23,13,5,1,d,0);
    for(int r=0;r<rows;r++){
        int y=FIN_SETUP+196+24*r;
        fin.name[r]=fin_text(22,y,153,24,13,3,0,"",0);
        fin.time[r]=fin_text(177,y,80,24,13,5,1,"",0);
        fin.part[r]=fin_text(259,y,80,24,13,5,0,"",1);
        if(fin.graph){
            fin.delta[r]=fin_text(456,y,82,24,13,5,0,"",0);
            img_at(fin.root,0,1,399,y+9,0,5,1,1,1,.86f);
            fin.bar[r]=tr_of(last_go);
        }
    }
    finish_page();
    fin_line(foot);
    if(golds)wsprintfA(b,"*   %d new best segment%s",golds,golds==1?"":"s");
    else wsprintfA(b,"%d items collected",nspl);
    fin_text(22,foot+7,280,20,12,3,1,b,0);
    wsprintfA(b,"%02u.%02u.%u     %02u:%02u",st->d,st->mo,st->y,st->h,st->mi);
    fin_text(302,foot+7,236,20,12,5,0,b,1);
    wsprintfA(b,"Granny Legacy    /    4.4%s%s%s",stretch_aspect>0?"    Stretch":"",
        cfg("boost","enabled",0)?"    Boost":"",cfg("bright","exposure",0)||cfg("bright","gamma",0)?"    Bright":"");
    fin_text(22,foot+30,395,25,11,3,0,b,1);
    round_img(img_at(fin.root,0,1,430,foot+30,108,25,1,1,1,.13f),1);
    fin_text(430,foot+30,108,25,11,4,1,"R    Next run",0);
    fin.entered=GetTickCount64();fin.next=0;
    fin.held=GetAsyncKeyState(0x71)&0x8000;
    fade_group(fin.group,.55f);
    set_v2(m_anch_pos,fin.rt,-280,-fin.top-10);
}
static void finish_frame(int focus){
    if(!fin.root || t_state!=2 || frame_now<fin.next)return;
    fin.next=frame_now+12;
    if(fin.entered && frame_now>=fin.entered){
        float a=ease_out(frame_now-fin.entered,210);
        fade_group(fin.group,.55f+.45f*a);
        set_v2(m_anch_pos,fin.rt,-280,-fin.top-10*(1-a));
        if(a>=1)fin.entered=0;
    }
    if(fin.pages>1){
        int down=focus && (GetAsyncKeyState(0x71)&0x8000);
        if(down && !fin.held){fin.page=(fin.page+1)%fin.pages;finish_page();}
        fin.held=down;
    }
}
