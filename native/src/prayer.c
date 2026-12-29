#include "lunar.h"
/* Råslättsmoskén, Jönköping. Local Swedish wall clock, same as the TV. */
#include "home.h"
#include "prayer2026.h"
#include <math.h>
#include <time.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static const char *names[]={"Fajr","Dhuhr","Asr","Maghrib","Isha"};
typedef struct { char date[16]; short at[5]; int live; time_t retry; } Day;
typedef struct { Tex *tex; int w,h; char value[96]; } Caption;
static Day days[2];
static Caption title,detail,heading,place,rows[5],hours[5];
static Tex *moon;
static int next=-1,serial,refresh=1;
static float expand,velocity;
static Uint32 until;
static time_t stamp=-1;

static void label(Caption *c,const char *s,int size,int limit)
{
    if(!strcmp(c->value,s)) return;
    tex_free(&c->tex);
    snprintf(c->value,sizeof c->value,"%s",s);
    c->tex=text_fit(S.f_semi,size,18,s,limit,&c->w,&c->h);
}

/* Low-order lunar elongation, including anomaly and evection. Render a
 * spherical terminator, illuminated on the right while waxing in Sweden. */
static void phase(time_t now)
{
    static time_t hour=-1;
    if(hour==now/3600) return;
    hour=now/3600;
    double p=prayer_angle(now);
    double sx=sin(p),sz=-cos(p);
    unsigned char px[80*80*4];
    for(int y=0;y<80;y++) for(int x=0;x<80;x++) {
        double u=(x-39.5)/39,v=(y-39.5)/39,r=u*u+v*v;
        int lit=r<=1 && u*sx+sqrt(fmax(0,1-r))*sz>0;
        unsigned char *b=px+4*(80*y+x);
        b[0]=lit?255:125;b[1]=lit?226:135;b[2]=lit?166:167;b[3]=r>1?0:lit?255:r>.9?200:105;
    }
    tex_free(&moon);moon=r_tex(px,80,80);
}

typedef struct {
    char city[128];
    double lat,lon;
    int enabled,bar,overlay,corner,seconds,mask,sound;
} Options;
static Options opt={"Jönköping",57.78,14.16,1,1,1,0,5,31,0},saved;
static int parentRow,saving,loaded,offset,known;
static Caption note;
static float slide,slideV;
static time_t lastNotice;
static int local(void) { return !strcmp(opt.city,"Jönköping") && fabs(opt.lat-57.78)<.05 && fabs(opt.lon-14.16)<.08; }
int prayer_visible(void) { return opt.enabled && opt.bar; }
const char *prayer_value(void) { return opt.enabled?opt.city:T("Off"); }
static void reset_days(void)
{
    known=0;serial++;memset(days,0,sizeof days);refresh=1;until=0;slide=slideV=expand=velocity=0;
    if(!prayer_visible() && S.top_index==TOP_PRAYER) S.top_index=TOP_SETTINGS;
}
void prayer_preferences(cJSON *prefs)
{
    if(saving) return;
    cJSON *p=cJSON_GetObjectItem(prefs,"prayer");
    loaded=1;
    if(!p) return;
    Options old=opt;
    opt.enabled=!cJSON_IsFalse(cJSON_GetObjectItem(p,"enabled"));
    opt.bar=!cJSON_IsFalse(cJSON_GetObjectItem(p,"bar"));
    opt.overlay=!cJSON_IsFalse(cJSON_GetObjectItem(p,"overlay"));
    opt.sound=cJSON_IsTrue(cJSON_GetObjectItem(p,"sound"));
    opt.corner=(int)jnum(p,"corner")&3;
    opt.seconds=(int)jnum(p,"seconds");
    if(opt.seconds!=3 && opt.seconds!=10) opt.seconds=5;
    opt.mask=cJSON_GetObjectItem(p,"mask")?((int)jnum(p,"mask")&31):31;
    if(*jstr(p,"name")){
        text_fmt(opt.city,sizeof opt.city,"%s",jstr(p,"name"));
        opt.lat=jnum(p,"latitude");opt.lon=jnum(p,"longitude");
    }
    if(old.enabled!=opt.enabled || old.lat!=opt.lat || old.lon!=opt.lon || strcmp(old.city,opt.city)) reset_days();
    refresh=1;
}
static void save_options(void)
{
    cJSON *o=cJSON_CreateObject(),*p=cJSON_AddObjectToObject(o,"prayer");
    cJSON_AddStringToObject(p,"name",opt.city);
    cJSON_AddNumberToObject(p,"latitude",opt.lat);cJSON_AddNumberToObject(p,"longitude",opt.lon);
    cJSON_AddBoolToObject(p,"enabled",opt.enabled);cJSON_AddBoolToObject(p,"bar",opt.bar);
    cJSON_AddBoolToObject(p,"overlay",opt.overlay);cJSON_AddBoolToObject(p,"sound",opt.sound);
    cJSON_AddNumberToObject(p,"corner",opt.corner);cJSON_AddNumberToObject(p,"seconds",opt.seconds);
    cJSON_AddNumberToObject(p,"mask",opt.mask);
    char *data=cJSON_PrintUnformatted(o);
    if(data){ saving=1;net_post_for("/api/prefs",data,TAG_PRAYER_SAVE,0,0);free(data); }
    cJSON_Delete(o);
}
void prayer_saved(Result *r)
{
    saving=0;
    if(r->status!=200) {
        opt=saved;reset_days();toast("Kunde inte spara bönetider",3000);
        if(S.sheet.page==PAGE_PRAYER_PREF || S.sheet.page==PAGE_REMIND) prayer_settings(S.sheet.page,S.sheet.index);
    }
    refresh=1;
}
static void option(const char *text,int on,int code)
{
    char line[180];text_fmt(line,sizeof line,"%s   ·   %s",text,on?"På":"Av");
    sheet_add(line,ACT_PRAYER,code,0);
}
static const int leads[]={15,10,5,1,0};
void prayer_settings(int page,int index)
{
    static const char *corners[]={"Uppe till höger","Uppe till vänster","Nere till höger","Nere till vänster"};
    int sub=page==PAGE_REMIND;
    sheet_open(sub?"Påminnelser":"Bönetider");S.sheet.wide=1;
    S.sheet.page=page;S.sheet.parent=sub?PAGE_PRAYER_PREF:PAGE_GENERAL;
    S.sheet.parent_index=sub?4:parentRow;
    char line[200];
    if(sub) {
        for(int i=0;i<5;i++){
            if(i<4) snprintf(line,sizeof line,"%d min före",leads[i]);else strcpy(line,"Vid bönetid");
            option(line,opt.mask&(1<<i),10+i);
        }
        snprintf(line,sizeof line,"Placering   ·   %s",corners[opt.corner]);sheet_add(line,ACT_PRAYER,6,0);
        snprintf(line,sizeof line,"Visningstid   ·   %d s",opt.seconds);sheet_add(line,ACT_PRAYER,7,0);
        option("Ljud",opt.sound,8);
        sheet_add("Förhandsvisa notis",ACT_PRAYER,9,0);
    } else {
        sheet_body(local()?"Råslättsmoskén · Jönköping":"AlAdhan · Muslim World League");
        option("Bönetider",opt.enabled,1);
        text_fmt(line,sizeof line,"Stad   ·   %s",opt.city);sheet_add(line,ACT_PRAYER,2,0);
        option("Visa på hemskärmen",opt.bar,3);
        option("Notiser över andra appar",opt.overlay,4);
        sheet_add("Påminnelser",ACT_PRAYER,5,0);
    }
    S.sheet.index=index;
}
void prayer_city(const char *city,double lat,double lon)
{
    if(saving) return;
    saved=opt;opt.lat=lat;opt.lon=lon;
    text_fmt(opt.city,sizeof opt.city,"%s",city);opt.enabled=1;
    reset_days();save_options();prayer_settings(PAGE_PRAYER_PREF,1);
}
static void show_note(const char *s,int seconds)
{
    label(&note,s,32,475);until=(SDL_GetTicks()+1000*seconds)|1;
    if(opt.sound) snd_play(SND_SELECT,opt.corner%2?.1f:.9f);
}
void prayer_action(int code)
{
    if(!code){parentRow=S.sheet.index;prayer_settings(PAGE_PRAYER_PREF,0);return;}
    if(saving) return;
    saved=opt;
    switch(code){
    case 1: opt.enabled=!opt.enabled;reset_days();break;
    case 2: weather_action(ACT_WEATHER,1);return;
    case 3: opt.bar=!opt.bar;if(!opt.bar && S.top_index==TOP_PRAYER) S.top_index=TOP_SETTINGS;break;
    case 4: opt.overlay=!opt.overlay;break;
    case 5: prayer_settings(PAGE_REMIND,0);return;
    case 6: opt.corner=(opt.corner+1)%4;break;
    case 7: opt.seconds=opt.seconds==3?5:opt.seconds==5?10:3;break;
    case 8: opt.sound=!opt.sound;break;
    case 9: phase(time(NULL));show_note("Isha om 15 min",opt.seconds);return;
    default: if(code<10||code>14)return;opt.mask^=1<<(code-10);break;
    }
    save_options();prayer_settings(S.sheet.page,S.sheet.index);
}
int prayer_notifying(void){return slide>.002f;}
void prayer_notice(void)
{
    if(!prayer_notifying()||!note.tex) return;
    float w=note.w+120,x=opt.corner%2?70-90*(1-slide):1850-w+90*(1-slide);
    float y=opt.corner>=2?928:126;
    panel(0,x,y,w,86,43,1,0,slide);
    r_image(moon,x+22,y+21,44,44,255,255,255,255*slide,0);
    draw_text(note.tex,note.w,note.h,x+85,y+43-note.h/2,255*slide);
}

void prayer_result(Result *r)
{
    if(r->generation!=serial || (unsigned)r->index>1 || r->status!=200 || !r->body) return;
    Day *a=&days[r->index];
    cJSON *o=cJSON_Parse(r->body);
    if(!local() && o){
        cJSON *v=cJSON_GetObjectItem(o,"offset");
        if(!v && !r->index) v=cJSON_GetObjectItem(o,"Dhuhr");
        if(cJSON_IsNumber(v)){ known=1;offset=v->valueint;refresh=1; }
    }
    static const char *keys[]={"fajr","dhuhr","asr","maghreb","isha"};
    short values[5];
    int ok=o && !strcmp(jstr(o,"date"),a->date);
    for(int i=0;i<5 && ok;i++) {
        int h,m;
        const char *s=jstr(o,keys[i]);
        ok=(strlen(s)==5 || (strlen(s)==8 && !strcmp(s+5,":00"))) &&
            sscanf(s,"%2d:%2d",&h,&m)==2 && h>=0 && h<24 && m>=0 && m<60;
        if(ok) { values[i]=60*h+m; if(i && values[i]<=values[i-1]) ok=0; }
    }
    if(ok) { memcpy(a->at,values,sizeof values); a->live=1;refresh=1; }
    cJSON_Delete(o);
}

static void calendar(time_t now)
{
    struct tm tm;
    if(known){
        time_t civil=now+offset*60;
        if(!gmtime_r(&civil,&tm))return;
    } else if(!localtime_r(&now,&tm)) return;
    int minute=tm.tm_hour*60+tm.tm_min;
    char date[16];
    strftime(date,sizeof date,"%Y-%m-%d",&tm);
    if(strcmp(days[0].date,date)) {
        serial++;
        days[0]=days[1];days[1]=(Day){0};
        for(int i=0;i<2;i++) {
            Day *a=days+i;
            if(strcmp(a->date,date)) {
                *a=(Day){0};strcpy(a->date,date);
                if(local() && tm.tm_year==126) memcpy(a->at,jkpg[tm.tm_yday],sizeof a->at);
            }
            tm.tm_mday++;tm.tm_hour=12;tm.tm_isdst=-1;mktime(&tm);
            strftime(date,sizeof date,"%Y-%m-%d",&tm);
        }
    }
    for(int i=0;i<2;i++) {
        Day *a=days+i;
        if(saving || a->live || now<a->retry) continue;
        char body[96];
        snprintf(body,sizeof body,"{\"date\":\"%s\"}",a->date);
        a->retry=now+300;
        net_post_for("/api/prayer/day",body,TAG_PRAYER,i,serial);
    }
    phase(now);
    char buf[96];
    next=-1;
    for(int i=0;i<5;i++) {
        int m=days[0].at[i];
        if(m && m>=minute && next<0) next=i;
        if(m) snprintf(buf,sizeof buf,"%02d:%02d",m/60,m%60);else strcpy(buf,"– –");
        label(&hours[i],buf,30,125);
        label(&rows[i],names[i],30,250);
    }
    int tomorrow=next<0 && days[0].at[4] && days[1].at[0];
    int n=tomorrow?0:next;
    int at=n<0?0:days[tomorrow].at[n];
    int left=at+tomorrow*1440-minute;
    if(n>=0) snprintf(buf,sizeof buf,"%s  %02d:%02d",names[n],at/60,at%60);
    else strcpy(buf,"Bönetider");
    label(&title,buf,27,235);
    if(n<0) strcpy(buf,"Tider saknas");
    else if(!left) strcpy(buf,"Dags för bön");
    else if(left>=60) snprintf(buf,sizeof buf,"om %d h %d min",left/60,left%60);
    else snprintf(buf,sizeof buf,"om %d min",left);
    label(&detail,buf,24,192);
    label(&heading,n<0?"Bönetider":tomorrow?"Fajr i morgon":names[n],36,305);
    char location[180];text_fmt(location,sizeof location,"%s · %s",local()?"Råslättsmoskén":"AlAdhan",opt.city);
    label(&place,location,21,419);
    if(n>=0 && tm.tm_sec<opt.seconds && lastNotice!=now/60 && !S.idle_stage) {
        for(int i=0;i<5;i++) if(left==leads[i] && (opt.mask&(1<<i))) {
            if(left) snprintf(buf,sizeof buf,"%s om %d min",names[n],left);
            else snprintf(buf,sizeof buf,"Dags för %s",names[n]);
            lastNotice=now/60;show_note(buf,opt.seconds-tm.tm_sec);break;
        }
    }
}

Uint32 prayer_due(void) { return until; }
static int focused(void) { return S.zone==ZONE_TOP && S.top_index==TOP_PRAYER && !S.cc.open; }
void prayer_step(float dt,int *anim)
{
    time_t now=time(NULL);
    if(now<1735689600 || S.offscreen) return;
    if(loaded && opt.enabled && !saving && (stamp!=now/60 || refresh)) { refresh=0;stamp=now/60;calendar(now); }
    if(until && (Sint32)(until-SDL_GetTicks())<=0) { until=0; }
    if(S.reduce_motion) slide=until?1:0;
    else spring(&slide,&slideV,!!until,.34f,1,dt,anim);
    int show=focused() && !S.sheet.open && !S.cc.open && !S.recents.open;
    if(S.reduce_motion) { expand=show;velocity=0; }
    else spring(&expand,&velocity,show,.36f,1,dt,anim);
}
float prayer_w(void) { if(!prayer_visible())return 0;return 84+title.w+(detail.w+27)*expand; }
float prayer_x(void) { return weather_right()-(S.weather_width?S.weather_width+24:0)-prayer_w(); }
void prayer_bar(Uint8 alpha,int backdrop)
{
    if(!prayer_visible() || !title.tex || S.cc.t>=1) return;
    float x=prayer_x(),w=prayer_w(),cy=TOP_Y+BAR*.5f;
    Uint8 a=alpha*(1-fmaxf(0,S.cc.t));
    panel(backdrop,x,TOP_Y,w,BAR,BAR/2,1,S.top_s[TOP_PRAYER],a/255.f);
    if(backdrop) return;
    if(focused()) r_shape(x-5,TOP_Y-5,w+10,BAR+10,BAR/2+5,255,255,255,a,S.strong_focus?6:3,1,1);
    r_image(moon,x+15,cy-17,34,34,255,255,255,a,0);
    draw_text(title.tex,title.w,title.h,x+61,cy-title.h*.5f,a);
    if(expand>.85f) r_image(detail.tex,x+w-18-detail.w,cy-detail.h*.5f,detail.w,detail.h,255,225,166,a*fminf(1,(expand-.85f)/.15f),0);
}
void prayer_draw(void)
{
    float t=fmaxf(0,fminf(1,S.sheet.t)),scale=.88f+.12f*t;
    float x=fmaxf(42,prayer_x()+prayer_w()/2-231*scale),y=TOP_Y+BAR+23-18*(1-t);
    S.sheet.px=x;S.sheet.py=y;S.sheet.pw=462*scale;S.sheet.ph=557*scale;
    Uint8 a=255*cc_fade(t);
    if(!a) return;
    r_transform(scale,x,y);
    panel(0,0,0,462,125,43,1,0,a/255.f);
    r_image(moon,34,27,71,71,255,255,255,a,0);
    draw_text(heading.tex,heading.w,heading.h,132,44-heading.h/2,a);
    draw_text(detail.tex,detail.w,detail.h,133,85-detail.h/2,a);
    for(int i=0;i<5;i++) {
        float top=138+i*78;
        int c=i==next?24:255;
        if(i==next) r_shape(0,top,462,68,34,247,247,250,a,0,1,1);
        else panel(0,0,top,462,68,34,1,0,a/255.f);
        Caption *l=rows+i,*h=hours+i;
        r_image(l->tex,39,top+34-l->h/2,l->w,l->h,c,c,c,a,0);
        r_image(h->tex,423-h->w,top+34-h->h/2,h->w,h->h,c,c,c,a,0);
    }
    draw_text(place.tex,place.w,place.h,231-place.w/2,528,a);
    r_transform(1,0,0);
}
