// Unity's RGBA32 path, verified against this build's 4-argument constructor.
static void *skin_texture_cls,*skin_color_cls,*skin_raw_type;
static const void *skin_uv,*skin_alpha;
static void *skin_group;
static float ease_out(u64 elapsed,u32 duration){
    if(elapsed>=duration)return 1;
    float t=1-(float)elapsed/duration;
    return 1-t*t*t;
}
static void fade_group(void *g,float alpha){
    if(!g || !skin_alpha)return;
    void *args[]={&alpha};inv(skin_alpha,g,args);
}
static const void *skin_ctor,*skin_pixels,*skin_apply,*skin_set,*skin_create,*skin_sprite,*skin_type,*skin_destroy;
static void *(*skin_array)(void *,u64);
static void *skin_tile[2],*skin_tex[2],*media_tex,*media_pixels;
static int skin_ok;
static void skin_init(void *ga,void *dom){
    if(!hud_ok)return;
    t_asm_open ao=(t_asm_open)GetProcAddress(ga,"il2cpp_domain_assembly_open");
    t_asm_img ai=(t_asm_img)GetProcAddress(ga,"il2cpp_assembly_get_image");
    skin_array=(void *(*)(void *,u64))GetProcAddress(ga,"il2cpp_array_new");
    if(!ao||!ai||!skin_array)return;
    skin_texture_cls=find_cls(dom,ao,ai,"UnityEngine.CoreModule","UnityEngine","Texture2D");
    skin_color_cls=find_cls(dom,ao,ai,"UnityEngine.CoreModule","UnityEngine","Color32");
    void *raw=find_cls(dom,ao,ai,"UnityEngine.UI","UnityEngine.UI","RawImage");
    void *sprite=find_cls(dom,ao,ai,"UnityEngine.CoreModule","UnityEngine","Sprite");
    void *obj=find_cls(dom,ao,ai,"UnityEngine.CoreModule","UnityEngine","Object");
    void *group=find_cls(dom,ao,ai,"UnityEngine.UIModule","UnityEngine","CanvasGroup");
    if(group){skin_alpha=h_meth(group,"set_alpha",1);if(skin_alpha)skin_group=h_type_obj(h_class_type(group));}
    if(!skin_texture_cls||!skin_color_cls||!obj)return;
    skin_destroy=h_meth(obj,"Destroy",1);
    skin_ctor=h_meth(skin_texture_cls,".ctor",4);
    skin_pixels=h_meth(skin_texture_cls,"SetPixels32",1);
    skin_apply=h_meth(skin_texture_cls,"Apply",2);
    if(raw){skin_uv=h_meth(raw,"set_uvRect",1);skin_raw_type=h_type_obj(h_class_type(raw));skin_set=h_meth(raw,"set_texture",1);}
    if(sprite)skin_create=h_meth(sprite,"Create",7);
    skin_sprite=h_meth(c_Image,"set_sprite",1);
    skin_type=h_meth(c_Image,"set_type",1);
    skin_ok=skin_ctor && skin_pixels && skin_apply && skin_destroy;
    logs(skin_ok?"hud: rgba ready":"hud: no rgba API");
}
static void skin_release(void *v){
    if(v && skin_destroy){void *a[]={v};inv(skin_destroy,0,a);}
}
static void skin_clear(void){
    for(int i=0;i<2;i++){
        skin_release(skin_tile[i]);skin_release(skin_tex[i]);
        skin_tile[i]=skin_tex[i]=0;
    }
    skin_release(media_tex);media_tex=media_pixels=0;
}
static void *skin_alloc(int w,int h){
    if(!skin_ok)return 0;
    void *tex=gc_scene_keep(h_obj_new(skin_texture_cls));
    if(!tex)return 0;
    int fmt=4;unsigned char mip=0;
    void *a[]={&w,&h,&fmt,&mip},*exc=0;
    h_invoke(skin_ctor,tex,a,&exc);
    return exc?0:tex;
}
static int skin_upload(void *tex,void *pixels){
    if(!tex||!pixels)return 0;
    unsigned char no=0;
    void *a[]={pixels},*b[]={&no,&no},*exc=0;
    h_invoke(skin_pixels,tex,a,&exc);
    if(!exc)h_invoke(skin_apply,tex,b,&exc);
    return exc==0;
}
static void skin_prepare(void){
    if(!skin_ok||!skin_create||!skin_type||!skin_sprite)return;
    for(int k=0;k<2;k++){
        int r=k?5:11,n=2*r+4;
        void *tex=skin_tex[k]=skin_alloc(n,n);
        void *pix=gc_scene_keep(skin_array(skin_color_cls,n*n));
        if(!tex||!pix)return;
        u32 *out=(u32*)((char*)pix+32);
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            int dx=r-(x<n/2?x:n-1-x),dy=r-(y<n/2?y:n-1-y);
            int count=0;
            for(int j=1;j<8;j+=2)for(int i=1;i<8;i+=2){
                int a=dx>0?dx*8-i:0,b=dy>0?dy*8-j:0;
                count+=a*a+b*b<=64*r*r;
            }
            out[y*n+x]=0xffffffu|((u32)(count*255/16)<<24);
        }
        if(!skin_upload(tex,pix))return;
        float rect[]={0,0,(float)n,(float)n},pivot[]={.5f,.5f},ppu=100,edge=(float)r+1;
        float border[]={edge,edge,edge,edge};
        int zero=0;
        void *args[]={tex,rect,pivot,&ppu,&zero,&zero,border};
        skin_tile[k]=gc_scene_keep(inv(skin_create,0,args));
    }
}
static void round_img(void *img,int small){
    if(!img||!skin_tile[small])return;
    void *a[]={skin_tile[small]};
    inv(skin_sprite,img,a); set_int(skin_type,img,1);
}
