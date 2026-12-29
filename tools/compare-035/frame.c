/* Host-only comparison. Link against both launchers, never the TV packages. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <assert.h>
#include "home.h"

static double ms(clockid_t clock) {
    struct timespec t;
    clock_gettime(clock, &t);
    return 1000.*t.tv_sec + 1e-6*t.tv_nsec;
}
static Uint32 fixed;
Uint32 __real_SDL_GetTicks(void);
Uint32 __wrap_SDL_GetTicks(void) {return fixed ? fixed : __real_SDL_GetTicks();}
time_t __wrap_time(time_t *p) {time_t t = 1776000000; if(p) *p=t; return t;}
int __real_render(float, const char *);
Tex *__real_r_tex(const unsigned char *,int,int);
static int uploads;
Tex *__wrap_r_tex(const unsigned char *p, int w, int h) {++uploads; return __real_r_tex(p,w,h);}
Tex *__real_r_tex_alpha(const unsigned char *,int,int);
Tex *__wrap_r_tex_alpha(const unsigned char *p, int w, int h) {++uploads; return __real_r_tex_alpha(p,w,h);}
static int moving;
static const char *shots;
static int frame,check;
static char snap_name[640];
void __real_r_present(void);
void __wrap_r_present(void) {
    if (*snap_name) {
        static unsigned char pixels[1920*1080*4], before[sizeof pixels];
        int w,h;
        assert(r_read_pixels(pixels,&w,&h)&&w==1920&&h==1080);
        FILE *f=fopen(snap_name,check?"rb":"wb");assert(f);
        if(check){
            assert(fread(before,1,sizeof before,f)==sizeof before);
            int diff=0,maxd=0;
            if(memcmp(before,pixels,sizeof before)){
                for(size_t j=0;j<sizeof pixels;j++){
                    int d=abs(before[j]-pixels[j]);
                    if(d){diff++; if(d>maxd)maxd=d;}
                }
            }
            printf("check,%s,%d,%d,0,0\n",strrchr(snap_name,'/')+1,diff,maxd);
        } else assert(fwrite(pixels,1,sizeof pixels,f)==sizeof pixels);
        fclose(f);snap_name[0]=0;
    }
    __real_r_present();
}

static void tick(const char *test, int k, int snap) {
    char path[512];
    const char *shot = NULL;
    if(shots && test) {
        snprintf(snap_name,sizeof snap_name,"%s/%s-%02d.rgba",shots,test,k);
    }
    if(shots && snap && getenv("HP_PNG")) {
        snprintf(path,sizeof(path),"%s/%s/native-%s-%02d.png",shots,check?"after":"before",test,k);
        shot = path;
    }
    fixed=30000+(++frame*1000)/60;
    double start = ms(CLOCK_MONOTONIC);
    moving=__real_render(1.f/60,shot);
    r_finish();
    double cost = ms(CLOCK_MONOTONIC)-start;
    if(test) printf("frame,%s,%d,%.5f,%d,%d\n",test,k,cost,S.focus,S.sheet.cat);
}
static void page(const char *test, int k, int pg, int idx) {
    uploads=0;
    double start = ms(CLOCK_THREAD_CPUTIME_ID);
    settings_page(pg,idx);
    double cost = ms(CLOCK_THREAD_CPUTIME_ID)-start;
    if (test) printf("cpu,%s,%d,%.5f,%d,%d\n",test,k,cost,uploads,S.sheet.n);
}
int __wrap_render(float dt,const char *ignored) {
    static int calls,settled;
    static double launched;
    if(!calls && getenv("HP_AB_LAUNCH")) launched=atof(getenv("HP_AB_LAUNCH"));
    if (++calls==1) fprintf(stderr,"first render entered at %u ms\n",SDL_GetTicks());
    int n = 0;
    for(int j=0;j<S.napps;j++) if(S.apps[j].logo_tex) n++;
    if (calls%25==0) fprintf(stderr,"prep %d: %d apps, %d items, %d logos, cc=%d, zone=%d, sheet=%d\n",calls,S.napps,S.nitems,n,S.cc.n,S.zone,S.sheet.open);
    if(calls>180) { fprintf(stderr,"bad fixture\n"); exit(2); }
    if (S.nitems<14 || n<14 || !S.cc.n || ++settled<8) {
        __real_render(0.04f,NULL); r_finish();
        if (launched && calls==1)
            printf("wall,first_frame,0,%.5f,%d,%d\n",ms(CLOCK_MONOTONIC)-launched,n,S.cc.n);
        if (launched && settled==1) {
            printf("wall,icons_visible,0,%.5f,%d,%d\n",ms(CLOCK_MONOTONIC)-launched,n,S.cc.n);
            if(getenv("HP_AB_START_ONLY")) {fflush(NULL);_Exit(0);}
        }
        return 1;
    }
    assert(S.focus==0 && !S.sheet.open && S.zone==ZONE_GRID && !S.reduce_motion);
    fprintf(stderr,"ready at %d: %d apps, %d items, %d logos, cc=%d\n",calls,S.napps,S.nitems,n,S.cc.n);
    shots=getenv("HP_AB_SHOTS");check=!!getenv("HP_CHECK");
    fprintf(stderr,"targets %zu bytes, %zu texture bytes\n",r_target_bytes(),r_texture_bytes(NULL));
    fixed=29000;
    S.last_input=fixed;
    for(int i=0;i<4;i++){fixed+=25; __real_render(.04f,NULL);r_finish();}
    for(int i=0;i<120;i++) update(1.f/60);
    __real_render(1.f/60,NULL); r_finish();
    uploads=0;
    double warm_start=ms(CLOCK_THREAD_CPUTIME_ID);
    cc_warm();
    printf("cpu,cc_warm,0,%.5f,%d,%d\n",ms(CLOCK_THREAD_CPUTIME_ID)-warm_start,uploads,S.cc.n);
    tick("home",0,1);
    for(int k=0;k<24;k++){
        if(k%8==0) move_focus(k%16 ? -1 : 1,0);
        tick("horizontal",k,k==0||k==5||k==13||k==31);
    }
    for(int k=0;k<24;k++) {
        if(k==0||k==16) move_focus(0,k==0?1:-1);
        tick("vertical",k,k==0||k==7||k==15||k==24||k==31);
    }
    for(int i=0;i<120;i++) update(1.f/60);
    cc_open();
    for(int k=0;k<18;k++) tick("control",k,k==0||k==4||k==12||k==23);
    cc_close();
    for(int k=0;k<12;k++) tick(NULL,k,0);
    for(int k=0;k<18;k++) {
        if(k%6==0) page("first_pages",k,PAGE_MAIN,k/6);
        tick("settings",k,k==0||k==5||k==11||k==17||k==23);
    }
    if(shots){
        int count=S.sheet.ncat;
        for(int i=0;i<count;i++){
            settings_page(PAGE_MAIN,i);
            tick("categories",i,1);
        }
        for(int i=0;i<3;i++){
            S.large_text=i;
            settings_page(PAGE_DISPLAY,0);
            tick("text-size",i,1);
        }
        S.large_text=0;
    } else {
        for(int k=-8;k<80;k++) page(k<0?NULL:"categories",k,PAGE_MAIN,(k+8)%4);
        for(int k=-8;k<80;k++) page(k<0?NULL:"rebuild",k,PAGE_DISPLAY,(k+8)%3);
    }
    sheet_close();
    r_finish(); fflush(NULL);_Exit(0);
}
