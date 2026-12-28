/* Host-only comparison. Link against both launchers, never the TV packages. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <assert.h>
#include "home.h"

static Uint32 fixed;
Uint32 __real_SDL_GetTicks(void);
Uint32 __wrap_SDL_GetTicks(void) {return fixed ? fixed : __real_SDL_GetTicks();}
time_t __wrap_time(time_t *p) {time_t t = 1798376760; if(p) *p=t; return t;}
int __real_render(float, const char *);
Tex *__real_r_tex(const unsigned char *,int,int);
static int uploads;
Tex *__wrap_r_tex(const unsigned char *p, int w, int h) {++uploads; return __real_r_tex(p,w,h);}
Tex *__real_r_tex_alpha(const unsigned char *,int,int);
Tex *__wrap_r_tex_alpha(const unsigned char *p, int w, int h) {++uploads; return __real_r_tex_alpha(p,w,h);}
static int nframe;
static int tick(int frame) {
    char path[512];
    const char *name = NULL;
    if (frame >= 0 && getenv("HP_FRAMES")) {
        snprintf(path,sizeof path,"%s/%03d.png",getenv("HP_FRAMES"),frame);
        name = path;
    }
    fixed=30000+(++nframe*1000)/60;
    int a=__real_render(1.f/60,name);
    r_finish();
    if (S.sheet.open && S.sheet.page==PAGE_FORECAST) {
        assert(S.sheet.px+S.sheet.pw == top_x()-28 && S.sheet.py == TOP_Y);
        assert(S.sheet.px>40 && S.sheet.py+S.sheet.ph <= H-40);
    }
    return a;
}
static void key(SDL_Keycode k) {
    SDL_KeyboardEvent ev={0};ev.keysym.sym=k;on_key_down(&ev);
    if(k==SDLK_RETURN) ok_release();
}
int __wrap_render(float dt,const char *ignored) {
    static int calls,settled;
    int logos = 0;
    for(int j=0;j<S.napps;j++) if(S.apps[j].logo_tex) logos++;
    if (++calls>200) {fprintf(stderr,"Fixture not ready cc=%d apps=%d logos=%d pill=%d page=%d\n",S.cc.n,S.nitems,logos,S.weather_width,S.sheet.page);exit(2);}
    if (S.nitems<14 || logos<14 || !S.cc.n || !S.weather_width || ++settled<8) {
        __real_render(.04f,NULL);r_finish();return 1;
    }
    assert(!S.sheet.open && !S.reduce_motion);
    fixed=29000;S.last_input=fixed;S.hide_hints=1;
    enter_top(0);
    key(SDLK_LEFT);
    assert(S.zone==ZONE_TOP && S.top_index==TOP_WEATHER);
    for(int i=0;i<60;i++) tick(-1);
    tick(0);
    uploads=0;
    key(SDLK_RETURN);
    printf("Textures at first OK (incl. labels): %d\n",uploads);
    assert(S.sheet.page==PAGE_FORECAST && S.sheet.t==0);
    float w=S.weather_width,h=BAR;
    uploads=0;
    for(int i=1;i<=16;i++) {
        tick(i);
        assert(S.sheet.pw>=w && S.sheet.ph>=h);
        w=S.sheet.pw;h=S.sheet.ph;
    }
    assert(S.sheet.t==1 && w>=900 && h>500);
    printf("Opened at [%g %g %g %g]. Uploads while growing: %d\n",S.sheet.px,S.sheet.py,w,h,uploads);
    int anim=1;
    for(int i=0;i<70;i++) anim=tick(-1);
    printf("Idle animation flag: %d\n",anim);
    assert(!anim && uploads==0);
    tick(17);
    key(SDLK_ESCAPE);
    assert(S.sheet.folding);
    for(int i=18;i<=30;i++) {
        tick(i);
        if(S.sheet.open) {
            assert(S.sheet.pw<=w && S.sheet.ph<=h);
            w=S.sheet.pw;h=S.sheet.ph;
        }
    }
    assert(!S.sheet.open && !S.ghost.on && S.top_index==TOP_WEATHER && uploads==0);
    assert(!tick(-1));
    printf("Closed to the weather pill, uploads since open: %d\n",uploads);
    int px=(int)(weather_right()-S.weather_width/2),py=TOP_Y+BAR/2;
    S.top_index=TOP_SETTINGS;
    assert(pointer_at(px,py,1) && S.top_index==TOP_WEATHER);
    ok_release();
    assert(S.sheet.page==PAGE_FORECAST);
    for(int i=0;i<6;i++) tick(-1);
    key(SDLK_ESCAPE);tick(-1);
    float progress=S.sheet.t;
    key(SDLK_RETURN);
    assert(!S.sheet.folding && S.sheet.t==progress);
    for(int i=0;i<16;i++) tick(-1);
    assert(pointer_at((int)(S.sheet.px+S.sheet.pw/2), (int)(S.sheet.py+S.sheet.ph-PAD-SHEET_BH/2),1));
    ok_release();tick(-1);assert(S.sheet.folding);
    key(SDLK_RIGHT);
    assert(!S.sheet.open && S.top_index==TOP_SETTINGS);
    S.reduce_motion=1; S.large_text=1; S.high_contrast=1; S.strong_focus=1;
    tick(-1);
    assert(pointer_at((int)(weather_right()-30), TOP_Y+BAR/2,1));
    ok_release();assert(S.sheet.t==1);
    tick(31);key(SDLK_ESCAPE);
    assert(!S.sheet.open && !S.ghost.on);
    puts("PASS: focus, pointer, Back button, rapid reversal, navigation during close, large text, high contrast, reduced motion.");
    fflush(NULL);_Exit(0);
}
