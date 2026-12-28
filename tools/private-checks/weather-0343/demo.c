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
        assert(fabsf(S.sheet.px+S.sheet.pw-RIGHT)<.01f);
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
    if (S.nitems<12 || logos<12 || !S.cc.n || !S.weather_width || ++settled<8) {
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
    uploads=0;
    for(int i=1;i<=41;i++) tick(i);
    for(int i=0;i<20;i++) tick(-1);
    assert(S.sheet.t==1 && S.sheet.px==cc_grid_x() && S.sheet.py==cc_grid_y() && S.sheet.n==5);
    assert(!tick(-1) && uploads==0);
    puts("Opened cleanly");
    for(int i=0;i<4;i++){key(SDLK_DOWN);tick(42+i);assert(S.sheet.index==i+1);}
    key(SDLK_ESCAPE);
    assert(S.sheet.folding);
    for(int i=46;i<=72;i++) tick(i);
    for(int i=0;i<20;i++) tick(-1);
    assert(!S.sheet.open && !S.ghost.on && S.top_index==TOP_WEATHER && uploads==0);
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
    for(int i=0;i<46;i++) tick(-1);
    assert(pointer_at((int)(S.sheet.px+S.sheet.pw/2), (int)(S.sheet.py+S.sheet.ph-WX_ROW/2),1) && S.sheet.index==4);
    ok_release();tick(-1);assert(S.sheet.folding);
    key(SDLK_RIGHT);
    assert(!S.sheet.open && S.top_index==TOP_SETTINGS);
    S.reduce_motion=1; S.large_text=2; S.high_contrast=1; S.strong_focus=1;
    tick(-1);
    assert(pointer_at((int)(weather_right()-30), TOP_Y+BAR/2,1));
    ok_release();assert(S.sheet.t==1);
    tick(73);key(SDLK_ESCAPE);
    assert(!S.sheet.open && !S.ghost.on);
    S.large_text=S.high_contrast=S.strong_focus=0;
    settings_page(PAGE_DISPLAY,0);
    for (int i=0;i<S.sheet.n;i++) if(S.sheet.it[i].arg==PAGE_VISIBLE_INPUTS && S.sheet.it[i].act==ACT_MORE) S.sheet.index=i;
    tick(74);ok_release();tick(75);
    assert(S.sheet.page==PAGE_VISIBLE_INPUTS);
    S.hidden_inputs=4;
    inputs_rebuild();personal_page(PAGE_VISIBLE_INPUTS,2);tick(76);
    sheet_close();tick(77);
    puts("PASS: focus, pointer, reverse, weather, accessibility, input settings");
    fflush(NULL);_Exit(0);
}
