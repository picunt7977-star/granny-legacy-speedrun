__declspec(dllimport) HANDLE WINAPI CreateFileMappingA(HANDLE,void*,u32,u32,u32,const char*);
__declspec(dllimport) void *WINAPI MapViewOfFile(HANDLE,u32,u32,u32,u64);
__declspec(dllimport) BOOL WINAPI UnmapViewOfFile(const void*);
#define MWIDTH 384
#define MHEIGHT 96
#define BYTES_DOCK (MWIDTH*MHEIGHT*4)
static char media_file[600],media_cmd[600];
static void *clock_text,*media_go;
static int visible,media_keys,watermark,media_on,last_minute;
static u64 next_media,next_clock,last_beat;
static volatile u32 *shared;
static u32 seen,beat;
static void reveal(int on){
    if(media_go && visible!=on){set_bool(m_set_active,media_go,on);visible=on;}
}
static void dock_close(void){
    if(shared)UnmapViewOfFile((const void*)shared);
    shared=0;seen=beat=0;
}
static int dock_map(void){
    HANDLE f=CreateFileA(media_file,0x80000000,7,0,3,0x80,0);
    if(f==(HANDLE)-1)return 0;
    HANDLE map=CreateFileMappingA(f,0,2,0,0,0);
    CloseHandle(f);
    if(!map)return 0;
    shared=(volatile u32*)MapViewOfFile(map,4,0,0,64+BYTES_DOCK+48*16);
    CloseHandle(map);
    last_beat=GetTickCount64();
    return shared!=0;
}

static u64 enter_at;
static void *media_group,*media_rt,*word_rt;
static void *rows[6],*row_go[6],*elapsed_t,*progress_rt,*rail_go,*divider;
static int widths[3],view_w[3],last_sec,last_progress,last_state,last_total;
static u32 atlas_seen,track_seen,play_ms,track_length,line_ms,line_span,player_flags,title_base;
static u64 motion_next,sample_time;
typedef struct {u32 start,end,left,right;} Word;
static Word words[48];
static int nwords,lit,second_width;
static float lyric_alpha,card_h,from_h,to_h;
static u64 change_at;
static void *marker,*marker_rt,*marker_go;
static void lyric_opacity(float alpha){
    if(alpha==lyric_alpha)return;
    lyric_alpha=alpha;
    float grey=nwords?.53f:1;
    set_color(rows[2],grey,grey,grey,alpha);
    if(second_width)set_color(rows[5],grey,grey,grey,alpha);
    if(nwords){
        set_color(rows[4],1,1,1,alpha);
        set_color(marker,1,1,1,.87f*alpha);
    }
}
static float line_fade(u32 elapsed,u32 duration){
    if(duration<300)return 1;
    if(elapsed>=duration)return .18f;
    u32 remaining=duration-elapsed;
    if(remaining>=125)return 1;
    float t=(float)remaining/125;
    return .18f+.82f*t*t*(3-2*t);
}

static void crop(int i,float left,int top,int w,int h){
    float rect[]={left/MWIDTH,1.f-(float)(top+h)/MHEIGHT,(float)w/MWIDTH,(float)h/MHEIGHT};
    void *args[]={rect}; inv(skin_uv,rows[i],args);
}
static int make_player(void){
    void *base=img_at(hud_root,.5f,1,-156,watermark?49:12,312,70,PANEL);
    if(!base)return 0;
    round_img(base,0);media_go=last_go;reveal(0);
    media_rt=tr_of(media_go);media_group=skin_group?add_comp(media_go,skin_group):0;
    media_tex=skin_alloc(MWIDTH,MHEIGHT);
    media_pixels=gc_scene_keep(skin_array(skin_color_cls,MWIDTH*MHEIGHT));
    if(!media_tex||!media_pixels)return 0;
    for(int i=0;i<6;i++){
        void *go=row_go[i]=new_go("Track");
        if(!go)return 0;
        void *raw=rows[i]=add_comp(go,skin_raw_type);
        if(!raw)return 0;
        set_parent(go,media_go);
        if(m_raycast)set_bool(m_raycast,raw,0);
        void *args[]={media_tex};inv(skin_set,raw,args);
    }
    word_rt=tr_of(row_go[4]);
    place_at(row_go[4],0,1,0,72,1,24);
    set_bool(m_set_active,row_go[4],0);
    place_at(row_go[3],0,1,9,9,52,52);crop(3,324,8,52,52);
    elapsed_t=txt_at(media_go,0,1,209,27,90,20,11,5,0,"");GREY(elapsed_t);
    img_at(media_go,0,1,12,54,287,2,1,1,1,.21f);rail_go=last_go;
    img_at(media_go,0,1,12,54,1,2,1,1,1,.98f);progress_rt=tr_of(last_go);
    img_at(media_go,0,1,13,69,286,1,1,1,1,.12f);divider=last_go;
    marker=img_at(media_go,0,1,0,92,1,1,1,1,1,1);
    marker_go=last_go;marker_rt=tr_of(marker_go);
    set_bool(m_set_active,marker_go,0);
    card_h=70;change_at=0;
    return elapsed_t && progress_rt && marker && marker_rt;
}
static void layout_track(int art,int extra){
    int x=art?71:13;
    set_bool(m_set_active,row_go[3],art);
    set_bool(m_set_active,divider,widths[2]>0);
    second_width=extra;
    from_h=card_h;to_h=extra?120:widths[2]?100:70;
    if(visible!=1){from_h=card_h=to_h;set_v2(m_size,media_rt,312,card_h);}
    change_at=frame_now;
    set_bool(m_set_active,row_go[5],extra!=0);
    if(extra){
        place_at(row_go[5],0,1,(312-extra)/2,92,extra,24);
        crop(5,0,72,extra,24);
    }
    lit=-1;
    set_bool(m_set_active,row_go[4],0);
    set_bool(m_set_active,marker_go,0);
    lyric_alpha=-1;lyric_opacity(.16f);
    for(int i=0;i<3;i++){
        int space=i==2?286:(i==1?207:299)-x;
        view_w[i]=widths[i]<space?widths[i]:space;
        set_bool(m_set_active,row_go[i],view_w[i]>0);
        place_at(row_go[i],0,1,i==2?(312-view_w[i])/2:x,i==2?72:(i==1?25:5),view_w[i],24);
        if(view_w[i])crop(i,0,i*24,view_w[i],24);
    }
    place_at(rail_go,0,1,x,54,299-x,2);
    set_v2(m_anch_pos,progress_rt,x,-54);
    last_sec=last_progress=last_state=last_total=-1;
}
// A fixed line with an independently cropped highlight. No horizontal translation.
static int playing_word(u32 pos){
    for(int i=0;i<nwords;i++)if(pos>=words[i].start && pos<words[i].end)return i;
    return -1;
}
static void karaoke(u32 pos){
    int i=playing_word(pos);
    if(i==lit)return;
    lit=i;
    if(i>=0){
        int row=(words[i].left>>16)&1;
        int a=words[i].left&65535,b=(int)words[i].right;
        int width=row?second_width:view_w[2];
        if(b>a && b<=width){
            int x=(312-width)/2+a,y=row?92:72;
            crop(4,(float)a,row?72:48,b-a,24);
            set_v2(m_size,word_rt,b-a,24);
            set_v2(m_anch_pos,word_rt,x,-y);
            set_v2(m_size,marker_rt,b-a,1.5f);
            set_v2(m_anch_pos,marker_rt,x,-y-21);
            set_bool(m_set_active,row_go[4],1);set_bool(m_set_active,marker_go,1);
            return;
        }
    }
    set_bool(m_set_active,row_go[4],0);set_bool(m_set_active,marker_go,0);
}
static void animate_track(u64 now){
    if(visible!=1 || now<motion_next)return;

    motion_next=now+(enter_at || change_at || nwords?16:70);
    if(enter_at){
        float a=ease_out(now-enter_at,250);
        set_v2(m_anch_pos,media_rt,-156,-(watermark?49.f:12.f)+9*(1-a));
        fade_group(media_group,a);
        if(a>=1)enter_at=0;
    }
    int playing=(player_flags&3)==1;
    u32 dt=playing?(now-sample_time<120?(u32)(now-sample_time):120):0;
    u32 pos=play_ms+dt;
    if(track_length && pos>track_length)pos=track_length;
    float alpha=nwords?line_fade(line_ms+dt,line_span):1;
    if(change_at){
        u64 elapsed=now-change_at;
        float f=ease_out(elapsed,170);
        if(from_h!=to_h){
            card_h=from_h+(to_h-from_h)*f;
            set_v2(m_size,media_rt,312,card_h);
        }
        alpha*=.16f+.84f*ease_out(elapsed,140);
        if(elapsed>=170)change_at=0;
    }
    lyric_opacity(alpha);
    if(nwords)karaoke(pos);
    int sec=pos/1000,total=track_length/1000;
    if(sec!=last_sec||total!=last_total||playing!=last_state){
        char b[64];
        if(total)wsprintfA(b,"%s%d:%02d / %d:%02d",playing?"":"II  ",sec/60,sec%60,total/60,total%60);
        else wsprintfA(b,"%s%d:%02d",playing?"":"II  ",sec/60,sec%60);
        set_text(elapsed_t,b);last_sec=sec;last_total=total;last_state=playing;
    }
    int progress=track_length?(int)((u64)pos*((player_flags&4)?228:286)/track_length):0;
    if(progress!=last_progress){set_v2(m_size,progress_rt,progress,2);last_progress=progress;}
}
static void dock_scene(void){
    dock_close();visible=-1;last_minute=-1;next_media=next_clock=0;media_keys=0;
    media_go=clock_text=0;
    watermark=hud_alive && cfg("hud","watermark",1);
    media_on=hud_alive && m_set_active && cfg("hud","media",1) && skin_ok && skin_raw_type && skin_set && skin_uv;
    if(watermark){
        void *bg=img_at(hud_root,.5f,1,-116,12,232,31,PANEL);
        round_img(bg,0);
        void *t=txt_at(hud_root,.5f,1,-103,12,58,31,14,3,1,"granny");
        if(t)set_color(t,ACCENT,1);
        t=txt_at(hud_root,.5f,1,-52,12,32,31,12,3,0,"legacy"); GREY(t);
        img_at(hud_root,.5f,1,-6,26,3,3,.55f,.55f,.55f,1);
        fps_t=txt_at(hud_root,.5f,1,1,12,36,31,13,5,1,"--");
        t=txt_at(hud_root,.5f,1,41,12,21,31,12,3,0,"fps");GREY(t);
        img_at(hud_root,.5f,1,62,26,3,3,.55f,.55f,.55f,1);
        clock_text=txt_at(hud_root,.5f,1,74,12,39,31,12,3,0,"--:--");
        fps_t0=GetTickCount64();fps_n=0;
    }
    if(!media_on)return;
    media_file[0]=media_cmd[0]=0;
    scat(media_file,g_dir);scat(media_file,"granny-dock.bin");
    scat(media_cmd,g_dir);scat(media_cmd,"granny-media.cmd");
    atlas_seen=track_seen=0;motion_next=enter_at=0;nwords=0;
    if(!make_player()){media_on=0;logs("media: no surface");}
}
static void dock_frame(int focus){
    if(!watermark&&!media_on)return;
    u64 now=frame_now;
    if(clock_text && now>=next_clock){
        next_clock=now+1000;
        SYSTIME tm;GetLocalTime(&tm);
        int minute=tm.h*60+tm.mi;
        if(minute!=last_minute){char b[16];wsprintfA(b,"%02u:%02u",tm.h,tm.mi);set_text(clock_text,b);last_minute=minute;}
    }
    if(!media_on)return;
    static u64 next_keys;
    if(visible!=1 || !focus)media_keys=0;
    else if(now>=next_keys){
        next_keys=now+4;
        int down=0;
        for(int i=0;i<3;i++)if(GetAsyncKeyState(0x75+i)&0x8000)down|=1<<i;
        int tap=down & ~media_keys;media_keys=down;
        if(tap){
            char c=(tap&1)?'1':(tap&2)?'2':'3';u32 n;
            HANDLE h=CreateFileA(media_cmd,0x40000000,0,0,2,0x80,0);
            if(h!=(HANDLE)-1){WriteFile(h,&c,1,&n,0);CloseHandle(h);}
        }
    }
    if(now<next_media){animate_track(now);return;}
    next_media=now+16;
    if(!shared&&!dock_map()){next_media=now+1500;return;}
    if(shared[2]!=beat){beat=shared[2];last_beat=now;}
    if(now>last_beat && now-last_beat>5500){reveal(0);dock_close();atlas_seen=track_seen=0;next_media=now+1500;return;}
    u32 rev=shared[0];
    if(rev==seen || (rev&1)){animate_track(now);return;}
    u32 meta[14];Word pending[48];
    for(int i=1;i<14;i++)meta[i]=shared[i];
    if(!meta[1]){if(shared[0]==rev){reveal(0);seen=rev;}return;}
    int changed=meta[3]!=atlas_seen;
    if(changed){
        if(meta[12]>48)return;
        for(u32 j=0;j<meta[12];j++){
            volatile u32 *w=shared+16+BYTES_DOCK/4+j*4;
            pending[j]=(Word){w[0],w[1],w[2],w[3]};
        }
        u32 *dst=(u32*)((char*)media_pixels+32);
        for(int i=0;i<BYTES_DOCK/4;i++)dst[i]=shared[i+16];
    }
    if(shared[0]!=rev)return;
    if(changed){
        if(!skin_upload(media_tex,media_pixels)){logs("media: texture upload failed");media_on=0;reveal(0);return;}
        for(int i=0;i<3;i++)widths[i]=meta[6+i]>950?950:(int)meta[6+i];
        nwords=meta[12];
        for(int j=0;j<nwords;j++)words[j]=pending[j];
        layout_track((meta[1]&4)!=0,meta[13]<=286?(int)meta[13]:0);atlas_seen=meta[3];
        if(visible!=1 || track_seen!=meta[11])enter_at=now;
        motion_next=0;
    }
    player_flags=meta[1];play_ms=meta[4];track_length=meta[5];
    if(track_seen!=meta[11] || play_ms<title_base){title_base=play_ms;track_seen=meta[11];}
    line_ms=meta[9];line_span=meta[10] ? meta[10] : 6500;
    sample_time=now;seen=rev;reveal(1);animate_track(now);
}
