#include "../src/pc_settings.c"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static float scale;
static int anisotropy,samples,want_fullscreen,actual_fullscreen,interval,limit;
void nv2a_gpu_set_render_scale(float value){scale=value;}
void nv2a_gpu_set_anisotropy(int value){anisotropy=value;}
void nv2a_gpu_set_msaa(int value){samples=value;}
static int temporal,occlusion,texture_mode=-1;static char texture_folder[MAX_PATH];
void nv2a_gpu_set_taa(int value){temporal=value;}
void nv2a_gpu_set_ambient_occlusion(int value){occlusion=value;}
void texture_folder_use(const char *folder,int mode){texture_mode=mode;snprintf(texture_folder,sizeof texture_folder,"%s",folder);}
void xbox_FramebufferSetFullscreen(int value){want_fullscreen=value;}
int xbox_FramebufferFullscreen(void){return actual_fullscreen;}
void xbox_SetPresentInterval(int value){interval=value;}
int xbox_GetPresentInterval(void){return interval;}
void xbox_SetFrameLimit(int value){limit=value;}
int xbox_GetFrameLimit(void){return limit;}
static float window_aspect;
void xbox_FramebufferSetWindowAspect(float value){window_aspect=value;}
static float view_degrees,weapon_more,cross_size;static int cross_kind=-1;
void pc_view_set(float fov,float weapon,int crosshair,float size){view_degrees=fov;weapon_more=weapon;cross_kind=crosshair;cross_size=size;}
int main(void)
{
    char temp[MAX_PATH],path[MAX_PATH],text[64];
    GetTempPathA(sizeof temp,temp);
    snprintf(path,sizeof path,"%ssam_video_%lu.ini",temp,GetCurrentProcessId());
    _putenv_s("RECOMP_PC_SETTINGS_FILE","");_putenv_s("RECOMP_RENDER_SCALE","");
    _putenv_s("RECOMP_VSYNC","");_putenv_s("RECOMP_FPS_CAP","");_putenv_s("RECOMP_RENDERER","");
    WritePrivateProfileStringA("pc_controls","fire","F",path);
    pc_settings_load(path);
    CHECK(scale==0 && anisotropy==16 && samples==1 && !interval && !limit && !want_fullscreen);
    CHECK(choices[PC_ASPECT]==COUNT(aspects)-1 && pc_settings_aspect()>=4.0f/3 && window_aspect==pc_settings_aspect());
    CHECK(!strcmp(getenv("RECOMP_RENDERER"),"d3d12")); /* what the runtime starts */
    pc_settings_step(PC_RENDERER,-1);pc_settings_value(PC_RENDERER,text,sizeof text);
    CHECK(!strcmp(text,"Vulkan (restart)") && !strcmp(getenv("RECOMP_RENDERER"),"d3d12"));
    GetPrivateProfileStringA("pc_settings","renderer","",text,sizeof text,path);CHECK(!strcmp(text,"Vulkan"));
    started_renderer=-1;_putenv_s("RECOMP_RENDERER","");pc_settings_load(path); /* the next start */
    CHECK(!strcmp(getenv("RECOMP_RENDERER"),"vulkan"));
    started_renderer=-1;_putenv_s("RECOMP_RENDERER","d3d11");pc_settings_load(path); /* set by hand */
    CHECK(choices[PC_RENDERER]==1 && !strcmp(getenv("RECOMP_RENDERER"),"d3d11"));
    choices[PC_ASPECT]=COUNT(aspects)-1;
    pc_settings_step(PC_ASPECT,1);CHECK(fabsf(pc_settings_aspect()-4.0f/3)<1e-6f && window_aspect==pc_settings_aspect());
    pc_settings_step(PC_ASPECT,-1);pc_settings_step(PC_ASPECT,-1);
    CHECK(fabsf(pc_settings_aspect()-64.0f/27)<1e-6f); /* 21:9 */
    pc_settings_value(PC_ASPECT,text,sizeof text);CHECK(!strcmp(text,"21:9"));
    pc_settings_step(PC_RESOLUTION,1);CHECK(scale==1);
    pc_settings_step(PC_RESOLUTION,1);CHECK(scale==1.5f);
    pc_settings_step(PC_RESOLUTION,1);CHECK(scale==2);
    pc_settings_step(PC_RESOLUTION,1);CHECK(scale==2.25f);      /* issue #6: 1080p, shown at the chosen shape */
    pc_settings_value(PC_RESOLUTION,text,sizeof text);CHECK(!strcmp(text,"2560 x 1080"));
    pc_settings_step(PC_ASPECT,-1);pc_settings_value(PC_RESOLUTION,text,sizeof text);CHECK(!strcmp(text,"1920 x 1080"));
    pc_settings_step(PC_ASPECT,1);
    GetPrivateProfileStringA("pc_settings","resolution","",text,sizeof text,path);CHECK(!strcmp(text,"1440 x 1080"));
    WritePrivateProfileStringA("pc_settings","resolution","1920 x 1080",path);pc_settings_load(path);
    CHECK(scale==2.25f && choices[PC_RESOLUTION]==4 && custom_scale<0);
    pc_settings_step(PC_RESOLUTION,-1);CHECK(scale==2);
    CHECK(view_degrees==90 && !weapon_more && cross_kind==CROSSHAIR_ORIGINAL && cross_size==1);   /* the game's own */
    CHECK(COUNT(crosshairs)==CROSSHAIRS && COUNT(weapon_degrees)==COUNT(weapon_fovs) && COUNT(crosshair_scales)==COUNT(crosshair_sizes) && COUNT(scales)==COUNT(resolutions));
    pc_settings_step(PC_FOV,1);CHECK(view_degrees==95);pc_settings_step(PC_FOV,-1);pc_settings_step(PC_FOV,-1);CHECK(view_degrees==85);
    pc_settings_step(PC_WEAPON_FOV,1);CHECK(weapon_more==5);pc_settings_step(PC_CROSSHAIR,-1);CHECK(cross_kind==CROSSHAIR_OFF);
    pc_settings_step(PC_CROSSHAIR_SIZE,1);CHECK(cross_size==0.8f);
    view_degrees=0;pc_settings_load(path);CHECK(view_degrees==85 && weapon_more==5 && cross_kind==CROSSHAIR_OFF && cross_size==0.8f);
    pc_settings_step(PC_AA,1);CHECK(samples==1 && temporal==3); /* SMAA */
    pc_settings_load(path);CHECK(samples==1 && temporal==3);
    pc_settings_step(PC_AA,1);CHECK(samples==2 && !temporal);
    pc_settings_step(PC_AA,1);CHECK(samples==4);
    CHECK(!temporal && !occlusion && texture_mode==-1); /* the extras: off, nothing asked of the renderer */
    choices[PC_AA]=4;pc_settings_step(PC_AA,1);CHECK(samples==1 && temporal==1);
    pc_settings_step(PC_AA,1);CHECK(samples==1 && temporal==2);
    pc_settings_step(PC_AA,1);CHECK(samples==1 && !temporal);
    choices[PC_AA]=2;pc_settings_step(PC_AA,1);CHECK(samples==4 && !temporal);
    pc_settings_step(PC_OCCLUSION,-1);CHECK(occlusion==3);
    pc_settings_step(PC_TEXTURES,1);CHECK(texture_mode==1 && !strncmp(texture_folder,path,strlen(texture_folder)) && path[strlen(texture_folder)]=='\\');
    pc_settings_step(PC_AF,-1);CHECK(anisotropy==8);
    pc_settings_step(PC_FRAMES,1);CHECK(limit==30);
    pc_settings_step(PC_FRAMES,1);CHECK(limit==60);
    pc_settings_step(PC_VSYNC,1);CHECK(interval==1);
    pc_settings_step(PC_DISPLAY,1);CHECK(want_fullscreen==1);
    pc_settings_poll();CHECK(choices[PC_DISPLAY]==1); /* asynchronous request is not undone */
    actual_fullscreen=1;pc_settings_poll();CHECK(choices[PC_DISPLAY]==1);
    actual_fullscreen=0;pc_settings_poll();CHECK(choices[PC_DISPLAY]==0); /* Alt+Enter */
    pc_settings_load(path);CHECK(scale==2 && samples==4 && anisotropy==8 && limit==60 && interval==1);
    CHECK(fabsf(pc_settings_aspect()-64.0f/27)<1e-6f); /* the aspect persists */
    GetPrivateProfileStringA("pc_controls","fire","",text,sizeof text,path);CHECK(!strcmp(text,"F"));
    _putenv_s("RECOMP_RENDER_SCALE","5");_putenv_s("RECOMP_FPS_CAP","75");_putenv_s("RECOMP_VSYNC","0");
    pc_settings_load(path);CHECK(scale==5 && limit==75 && interval==0);
    pc_settings_value(PC_RESOLUTION,text,sizeof text);CHECK(!strcmp(text,"5689 x 2400"));
    pc_settings_step(PC_AF,1); /* saving a custom value preserves it */
    _putenv_s("RECOMP_RENDER_SCALE","");_putenv_s("RECOMP_FPS_CAP","");_putenv_s("RECOMP_VSYNC","");
    pc_settings_load(path);CHECK(scale==5 && limit==75);
    CHECK(!pc_settings_weapon_wheel());pc_settings_step(PC_WEAPON_WHEEL,1);CHECK(pc_settings_weapon_wheel());
    pc_settings_load(path);CHECK(pc_settings_weapon_wheel());pc_settings_step(PC_WEAPON_WHEEL,-1);CHECK(!pc_settings_weapon_wheel());
    CHECK(!pc_settings_quick_save());pc_settings_step(PC_QUICK_SAVE,1);CHECK(pc_settings_quick_save());
    pc_settings_step(PC_VIDEO_DEFAULTS,1);CHECK(!pc_settings_quick_save());CHECK(scale==0 && limit==0 && samples==1 && anisotropy==16 && interval==0 && !occlusion && !texture_mode);
    WritePrivateProfileStringA("pc_settings","resolution","garbage",path);
    WritePrivateProfileStringA("pc_settings","msaa","99",path);
    pc_settings_load(path);CHECK(scale==0 && samples==1);
    _putenv_s("RECOMP_FPS_CAP","vblank");pc_settings_load(path);CHECK(limit==-2);
    DeleteFileA(path);puts("PC graphics live values, persistence, overrides and fullscreen synchronization passed");return 0;
}
