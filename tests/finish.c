// Exercise the real finish layout with a small in-memory Unity UI substitute.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef unsigned u32;
typedef unsigned long long u64;
typedef struct {int d,mo,y,h,mi;} SYSTIME;
#define MAXSPL 24
#define wsprintfA sprintf
#define streq(a,b) (!strcmp(a,b))
static struct { unsigned ms; const char *name; } spl[MAXSPL];
static int nspl,attempts=17,pace_finished=4,pace_started=17,t_state=2,key,graph=1;
static int stretch_aspect=1;
static const char *ENDING[]={"Door","Car","Sewer","Robot"};
static struct {int n,gold[25];char *route;} ref,*pace=&ref;
static int pace_match(int n){return n==ref.n;}
static const char *diff_name(int d){return "Easy";}
static u64 frame_now=100;
static int GetAsyncKeyState(int k){return key;}
static u64 GetTickCount64(void){return frame_now;}
static int cfg(const char *s,const char *k,int d){return !strcmp(k,"graph")?graph:d;}
static int pbs_delta(int i,int *v){*v=(i%2?124:-172)*(i+1);return 1;}
static void fmt_time(char *b,unsigned t){sprintf(b,"%02u:%02u.%03u",t/60000,t/1000%60,t%1000);}
static void fmt_delta(char *b,int t){sprintf(b,"%+.3f",t*.001);}
typedef struct {float x,y,w,h,grey,a;int size,align,bold,r;char text[256];} Node;
static Node nodes[128];
static int used;
static void *last_go,*hud_root,*skin_group,*m_anch_pos=(void*)1,*m_size=(void*)2;
static Node *node(float x,float y,float w,float h){
    assert(used<128);
    Node *n=&nodes[used++];*n=(Node){x,y,w,h,.92,1};return n;
}
static void *img_at(void *p,float ax,float ay,float x,float y,float w,float h,float r,float g,float b,float a){
    Node *n=node(x,y,w,h);n->grey=r;n->a=a;return last_go=n;
}
static void set_text(Node *n,const char *s){assert(strlen(s)<sizeof n->text);strcpy(n->text,s);}
static void *txt_at(void *p,float ax,float ay,float x,float y,float w,float h,int size,int align,int bold,const char *s){
    Node *n=node(x,y,w,h);n->size=size;n->align=align;n->bold=bold;set_text(n,s);return n;
}
static void set_color(Node *n,float r,float g,float b,float a){n->grey=r;}
#define GREY(t) set_color(t,.765,.765,.765,1)
static void *tr_of(void *p){return p;}
static void *add_comp(void *p,void *t){return p;}
static void round_img(Node *n,int small){n->r=small?5:11;}
static void fade_group(void *g,float a){}
static float ease_out(u64 t,u32 duration){return t>=duration?1:(float)t/duration;}
static void set_v2(void *m,Node *n,float x,float y){
    if(m==m_size){n->w=x;n->h=y;}else{n->x=x;n->y=-y;}
}
static int pref_get(const char *k,int d){
    if(streq(k,"GameSeed"))return -123456;
    if(streq(k,"Holiday"))return 2;
    return streq(k,"Granny") || streq(k,"GrannyWP") || streq(k,"GlitchesAndShit") || streq(k,"MoreTraps");
}
#include "../speedrun/runsettings.h"
#include "../speedrun/finish.h"
static void draw(void){
    printf("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 640 594' width='1280' height='1188'><rect width='640' height='594' fill='#242426'/><g transform='translate(40 39)' font-family='Liberation Sans,Arial,sans-serif'>\n");
    for(int i=0;i<used;i++){
        Node n=nodes[i];if(!i)n.x=n.y=0;
        int c=n.grey*255;
        printf("<g fill='rgb(%d,%d,%d)' opacity='%.2f'>",c,c,c,n.a);
        if(n.size)printf("<text x='%g' y='%g' text-anchor='%s' font-size='%d' font-weight='%d' xml:space='preserve'>%s</text>",n.x+n.w*(n.align-3)/2,n.y+n.h/2+n.size*.34,n.align==5?"end":n.align==4?"middle":"start",n.size,n.bold?700:400,n.text);
        else printf("<rect x='%g' y='%g' width='%g' height='%g' rx='%d'/>",n.x,n.y,n.w,n.h,n.r);
        puts("</g>");
    }
    puts("</g></svg>");
}
int main(void){
    const char *names[]={"Hammer","Padlock code","Safe key","Pliers","Padlock key","Master key"};
    SYSTIME st={13,12,2026,11,45};
    for(int count=0;count<=24;count++)for(int scenario=0;scenario<4;scenario++){
        used=key=0;ref.n=nspl=count;ref.route="Door";graph=scenario!=3;
        for(int i=0;i<count;i++){spl[i].name=names[i%6];spl[i].ms=3100*(i+1);ref.gold[i]=i==2?3300:2800;}
        if(count==6){unsigned times[]={2408,5163,8874,12029,15815,18600};for(int i=0;i<6;i++)spl[i].ms=times[i];ref.gold[2]=3900;}
        ref.gold[count]=2100;
        int ms=3100*count+5761,pb=scenario==0?0:scenario==1?ms+617:ms-250;
        finish_compare(0,ms);
        assert(fin.gold[count]==0);
        if(count>2)assert(fin.gold[2]);
        capture_run_settings();
        assert(run_settings.seed==-123456 && run_settings.flags[RUN_GLITCHES]==1);
        int *flags=run_settings.flags;
        if(scenario==0 || scenario==2)for(int j=0;j<RUN_FLAGS;j++)flags[j]=scenario==2;
        finish_card(ms,pb,0,0,flags[RUN_EXTRAS],0,run_settings.seed,scenario==3,flags,&st);
        int seen=0;
        for(int i=0;i<used;i++)for(int j=0;j<RUN_FLAGS;j++){
            if(!strcmp(nodes[i].text,MODS[j].label)){
                assert(!strcmp(nodes[i+1].text,flags[j]==2?"#2":flags[j]?"ON":"OFF"));
                assert(nodes[i].y<((Node*)fin.page_label)->y);
                seen|=1<<j;
            }
        }
        assert(seen==(1<<RUN_FLAGS)-1);
        assert(fin.pages>=1 && fin.pages<=4 && nodes[0].h<=515 && nodes[0].y+360>170 && nodes[0].y+nodes[0].h+370<720);
        for(int i=1;i<used;i++)assert(nodes[i].y>=0 && nodes[i].y+nodes[i].h<=nodes[0].h);
        if(count==6 && scenario==1)draw();
        int initial=used;
        for(int j=0;j<fin.pages;j++){
            assert(fin.page==j);
            key=32768;frame_now+=250;finish_frame(1);frame_now+=20;finish_frame(1);
            key=0;frame_now+=20;finish_frame(1);
            assert(used==initial);
        }
        assert(!fin.page && !fin.entered);
    }
}
