/* Weather is opt-in. The service owns HTTPS and the saved city. Only the
 * visible launcher refreshes the forecast, on its existing clock wakeups. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home.h"

typedef struct { char name[128], area[192]; double lat, lon; } City;
typedef struct { Tex *tex; int w,h; } Label;
static struct {
    struct Day { int lo,hi,rain,code,dow; } days[5];
    int ndays,port,lower,digits;
    City city, matches[6];
    int loaded, offer, enabled, saving, searching, serial, fetching, generation;
    int parent, general, col, ready, failed, temp, low, high, range, day, code;
    Uint32 next;
    char query[97];
    Label keys[4][10], info;
    int scale;
} WX;

static int read_city(City *c, cJSON *o)
{
    const char *name = jstr(o,"name");
    cJSON *a = cJSON_GetObjectItem(o,"latitude"), *b = cJSON_GetObjectItem(o,"longitude");
    if (!*name || strlen(name) >= sizeof c->name || !cJSON_IsNumber(a) || !cJSON_IsNumber(b) ||
        !(fabs(a->valuedouble) <= 90 && fabs(b->valuedouble) <= 180)) return 0;
    strcpy(c->name,name);
    c->lat = a->valuedouble;
    c->lon = b->valuedouble;
    const char *region = jstr(o,"admin1"), *country = jstr(o,"country");
    if (!strcmp(region,name)) region = "";
    text_fmt(c->area,sizeof c->area,"%s%s%s",region,*region && *country ? ", " : "",country);
    return 1;
}

const char *weather_value(void) { return WX.enabled ? WX.city.name : T("Off"); }

void weather_offer(int first)
{
    sheet_open(T("Show the weather?"));
    sheet_add(T("Choose a city"),ACT_WEATHER,1,0);
    sheet_add(T("No thanks"),ACT_WEATHER,2,0);
    S.sheet.page = first ? PAGE_WELCOME : PAGE_OFFER;
    S.sheet.locked = 1;
}

void weather_preferences(cJSON *prefs)
{
    if (WX.loaded || !cJSON_IsObject(prefs)) return;
    WX.loaded = 1;
    cJSON *w = cJSON_GetObjectItem(prefs,"weather");
    WX.offer = !w && S.onboarded;
    WX.enabled = read_city(&WX.city,w) && cJSON_IsTrue(cJSON_GetObjectItem(w,"enabled"));
}

void weather_after_skip(void)
{
    /* A skipped setup still gets the one optional question, just as on upgrade.
     * If prefs are still loading, weather_preferences sees onboarded instead. */
    if (WX.loaded && !WX.enabled && !*WX.city.name) WX.offer = 1;
}

void weather_tick(void)
{
    if (S.setup != SETUP_DONE || S.offscreen || S.away || S.idle_stage || !S.onboarded) return;
    if (WX.offer && !S.sheet.open && !S.cc.open && !S.recents.open && !WX.saving) {
        WX.offer = 0;
        weather_offer(0);
    }
    if (!WX.enabled || WX.saving || WX.fetching) return;
    if (WX.next && !SDL_TICKS_PASSED(SDL_GetTicks(),WX.next)) return;
    WX.fetching = 1;
    net_get_json("/api/weather/now",TAG_WEATHER_NOW,0,++WX.generation);
}

static const char *conditions(void)
{
    int c = WX.code;
    if (c == 0) return T("Clear");
    if (c <= 2) return T("Partly cloudy");
    if (c == 3) return T("Cloudy");
    if (c <= 48) return T("Fog");
    if (c >= 95) return T("Thunderstorms");
    if ((c >= 71 && c <= 77) || c == 85 || c == 86) return T("Snow");
    return T("Rain");
}

static void details(int index)
{
    sheet_open(T("Weather"));
    S.sheet.wide = 1;
    if (*WX.city.name) {
        char line[384];
        text_fmt(line,sizeof line,"%s%s%s",WX.city.name,*WX.city.area ? " · " : "",WX.city.area);
        sheet_body(line);
    }
    if (WX.enabled && WX.ready) {
        char now[256];
        text_fmt(now,sizeof now,"%s  ·  %d °C",conditions(),WX.temp);
        sheet_body(now);
        if (WX.range) {
            text_fmt(now,sizeof now,T("Today   Low %d°   High %d°"), WX.low, WX.high);
            sheet_body(now);
        }
    } else if (WX.enabled) sheet_body(WX.failed ? T("Weather unavailable. Retrying later.") : T("Updating weather…"));
    else sheet_body(T("Choose a city to see the weather beside the clock."));
    sheet_body(T("Open-Meteo  ·  GeoNames"));
    if (*WX.city.name) sheet_add(WX.enabled ? T("Turn weather off") : T("Turn weather on"),ACT_WEATHER,3,0);
    sheet_add(T("Choose a city"),ACT_WEATHER,1,0);
    sheet_add(T("Back"),ACT_WEATHER,4,0);
    S.sheet.page = PAGE_WEATHER;
    S.sheet.parent = PAGE_GENERAL;
    S.sheet.parent_index = WX.general;
    S.sheet.index = index < S.sheet.n ? index : 0;
}

static const char *const letters[3][10] = {
    {"A","B","C","D","E","F","G","H","I","J"},
    {"K","L","M","N","O","P","Q","R","S","T"},
    {"U","V","W","X","Y","Z","Å","Ä","Ö","É"}
};
static const char *key_name(int row, int col)
{
    if (WX.port && row==0 && WX.digits) {
        static const char *const number[]={"1","2","3","4","5","6","7","8","9","0"};
        return number[col];
    }
    if (WX.port && row<3 && WX.lower) {
        static const char *const small[3][10]={{"a","b","c","d","e","f","g","h","i","j"},
            {"k","l","m","n","o","p","q","r","s","t"},{"u","v","w","x","y","z","å","ä","ö","-"}};
        return small[row][col];
    }
    if (row < 3) return letters[row][col];
    if (WX.port) return col==0 ? "Aa" : col==1 ? "123" : col==2 ? T("Space") : col==3 ? T("Delete") : T("Save");
    return col == 0 ? T("Space") : col == 1 ? T("Delete") : T("Search");
}
static int count(int row) { return row == 3 ? (WX.port ? 5 : 3) : 10; }
static void select_key(int row, int col)
{
    S.sheet.index = row;
    WX.col = col;
    text_fmt(S.sheet.it[row].spoken,sizeof S.sheet.it[row].spoken,"%s",key_name(row,col));
}

void weather_clear_keys(void)
{
    for (int i=0;i<4;i++) for (int j=0;j<10;j++) tex_free(&WX.keys[i][j].tex);
    WX.searching = 0;
    WX.serial++;
}

static void prompt(const char *msg)
{
    while (S.sheet.nbody) tex_free(&S.sheet.body[--S.sheet.nbody]);
    char text[128];
    text_fmt(text,sizeof text,"%s  _", WX.query);
    int i = S.sheet.nbody++;
    S.sheet.body[i] = text_fit(S.f_semi,40,26,text,800,&S.sheet.bw[i],&S.sheet.bh[i]);
    sheet_body(msg ? msg : WX.port ? T("Save an empty name to use the original label.") : T("Enter at least two letters. Search via Open-Meteo."));
}

static void keyboard(void)
{
    sheet_open(WX.port ? T("HDMI names") : T("Search for a city"));
    S.sheet.wide = 1;
    S.sheet.page = PAGE_CITY;
    prompt(NULL);
    for (int i=0;i<4;i++) {
        SheetItem *it = &S.sheet.it[S.sheet.n++];
        it->act = ACT_WEATHER_KEY;
        it->arg = i;
    }
    select_key(0,0);
}

void hdmi_edit(int port)
{
    WX.port=port+1;
    WX.parent=PAGE_PORTS;
    WX.digits=WX.lower=0;
    text_fmt(WX.query,sizeof WX.query,"%s",S.ports[port]);
    keyboard();
}

void weather_page(int page, int index)
{
    if (page == PAGE_CITY) keyboard();
    else if (page == PAGE_OFFER) weather_offer(0);
    else details(index);
}

int weather_key(SDL_Keycode k)
{
    int page = S.sheet.page;
    if (WX.saving && (page == PAGE_OFFER || page == PAGE_WEATHER || page == PAGE_MATCHES || page == PAGE_WELCOME)) return 1;
    if (page == PAGE_OFFER && is_back(k)) { S.sheet.index = 1; return 1; }
    if (page != PAGE_CITY && page != PAGE_MATCHES) return 0;
    if (is_back(k)) {
        if (page == PAGE_MATCHES) keyboard();
        else settings_page(WX.parent,WX.port ? WX.port-1 : 0);
        return 1;
    }
    if (page != PAGE_CITY) return 0;
    int r = S.sheet.index, c = WX.col;
    if (k == SDLK_LEFT || k == SDLK_RIGHT) c = (c + count(r) + (k == SDLK_RIGHT ? 1 : -1)) % count(r);
    else if (k == SDLK_DOWN || k == SDLK_UP) {
        int n = (r + (k == SDLK_DOWN ? 1 : 3)) % 4;
        c = (2*c+1)*count(n)/(2*count(r));
        r = n;
    } else return 0;
    select_key(r,c);
    return 1;
}

int weather_pointer(int row, int x, int apply)
{
    float step = (S.sheet.pw-2*PAD)/count(row), dx = x-S.sheet.px-PAD;
    if (step <= 0 || dx < 0) return 0;
    int c = dx/step;
    if (c >= count(row) || fabsf(dx-(c+.5f)*step) > step*.5f-4) return 0;
    if (apply) select_key(row,c);
    return 1;
}

void weather_keys(int row, float x, float y, float w, int focused, Uint8 a)
{
    float step = w/count(row);
    for (int c=0;c<count(row);c++) {
        Label *l = &WX.keys[row][c];
        if (!l->tex) l->tex = text_fit(S.f_semi,S.large_text ? 39 : 32,22,key_name(row,c),step-16,&l->w,&l->h);
        int on = focused && WX.col == c, ink = on ? 20 : 255;
        float left = x+c*step+4;
        r_shape(left,y,step-8,SHEET_BH,24,245,249,255,on ? a : a/6,0,1,1);
        if (on && S.strong_focus) r_shape(left-3,y-3,step-2,SHEET_BH+6,27,255,255,255,a,3,1,1);
        r_image(l->tex,x+(c+.5f)*step-l->w*.5f,y+(SHEET_BH-l->h)*.5f,l->w,l->h,ink,ink,ink,a,0);
    }
}

static void type_key(int row)
{
    if (WX.searching) return;
    size_t n = strlen(WX.query);
    int cmd=WX.col-(WX.port ? 2 : 0);
    if (row==3 && cmd<0) {
        if (cmd==-2) WX.lower^=1; else WX.digits^=1;
        weather_clear_keys();
        return;
    }
    if (row == 3 && cmd == 2) {
        if (WX.port) { hdmi_save(WX.port-1,WX.query); return; }
        while (n && WX.query[n-1] == ' ') WX.query[--n] = 0;
        if (!n || !WX.query[1] || (n == 2 && (unsigned char)WX.query[0] >= 128)) {
            prompt(T("Enter at least two letters.")); return;
        }
        char data[160]; /* keyboard contains no JSON metacharacters */
        snprintf(data,sizeof data,"{\"query\":\"%s\"}",WX.query);
        WX.searching = 1;
        prompt(T("Searching…"));
        net_post_for("/api/weather/search",data,TAG_WEATHER_SEARCH,0,++WX.serial);
        return;
    }
    if (row == 3 && cmd == 1) {
        if (n) {
            do n--; while (n && ((unsigned char)WX.query[n] & 192) == 128);
            WX.query[n] = 0;
        }
    } else {
        const char *s = row == 3 ? " " : key_name(row,WX.col);
        if (row == 3 && (!n || WX.query[n-1] == ' ')) return;
        if (n + strlen(s) < sizeof WX.query) strcat(WX.query,s);
    }
    prompt(NULL);
}

static void save(City *city, int enabled)
{
    cJSON *o = cJSON_CreateObject(), *w = cJSON_AddObjectToObject(o,"weather");
    cJSON_AddBoolToObject(w,"enabled",enabled);
    if (*city->name) {
        cJSON_AddStringToObject(w,"name",city->name);
        cJSON_AddStringToObject(w,"admin1",city->area);
        cJSON_AddNumberToObject(w,"latitude",city->lat);
        cJSON_AddNumberToObject(w,"longitude",city->lon);
    }
    char *data = cJSON_PrintUnformatted(o);
    if (data) {
        WX.saving = 1;
        net_post_for("/api/prefs",data,TAG_WEATHER_SAVE,S.sheet.page,0);
        free(data);
    }
    cJSON_Delete(o);
}

void weather_action(Action a, int arg)
{
    if (WX.saving) return;
    if (a == ACT_WEATHER_KEY) type_key(arg);
    else if(a==ACT_CITY && WX.parent==PAGE_PRAYER_PREF) prayer_city(WX.matches[arg].name,WX.matches[arg].lat,WX.matches[arg].lon);
    else if (a == ACT_CITY) save(&WX.matches[arg],1);
    else if (!arg) { WX.general = S.sheet.index; details(0); }
    else if (arg == 1) { WX.port=0; WX.parent = S.sheet.page; WX.query[0] = 0; keyboard(); }
    else if (arg == 2) save(&WX.city,0);
    else if (arg == 3) save(&WX.city,!WX.enabled);
    else if (arg == 4) settings_page(PAGE_GENERAL,WX.general);
    else keyboard();
}

static void results(cJSON *o)
{
    WX.searching = 0;
    if (!o) { prompt(T("Could not search. Try again.")); return; }
    int n = 0;
    cJSON *item;
    cJSON_ArrayForEach(item,cJSON_GetObjectItem(o,"results")) {
        if (read_city(&WX.matches[n],item) && ++n == 6) break;
    }
    if (!n) { prompt(T("No matches. Check the spelling.")); return; }
    sheet_open(T("Choose a city"));
    S.sheet.page = PAGE_MATCHES;
    S.sheet.wide = 1;
    sheet_body(WX.parent==PAGE_PRAYER_PREF?"Välj stad för bönetider · AlAdhan":T("Select a city to turn on weather."));
    for (int i=0;i<n;i++) {
        City *c = &WX.matches[i];
        char name[360];
        text_fmt(name,sizeof name,"%s%s%s",c->name,*c->area ? " · " : "",c->area);
        sheet_add_w(name,ACT_CITY,i,0,750);
    }
    sheet_add(T("Edit search"),ACT_WEATHER,5,0);
}

static int temperature(cJSON *t) { return cJSON_IsNumber(t) && fabs(t->valuedouble) <= 100; }

void weather_result(Result *r)
{
    cJSON *o = r->status == 200 && r->body ? cJSON_Parse(r->body) : NULL;
    if (r->tag == TAG_WEATHER_SEARCH) {
        if (S.sheet.page == PAGE_CITY && WX.serial == r->generation) results(o);
    } else if (r->tag == TAG_WEATHER_SAVE) {
        WX.saving = 0;
        if (cJSON_IsObject(cJSON_GetObjectItem(o,"weather"))) {
            WX.loaded = WX.offer = WX.ready = WX.failed = WX.fetching = 0;
            WX.generation++;
            WX.next = 0; S.weather_width=0; S.top_index=TOP_SETTINGS;
            tex_free(&WX.info.tex);
            weather_preferences(o);
            int parent = r->index == PAGE_MATCHES ? WX.parent : r->index;
            if (S.sheet.page == r->index) {
                if (parent == PAGE_WELCOME) welcome_next();
                else if (parent == PAGE_OFFER) sheet_dismiss();
                else details(0);
            }
        } else toast(T("Could not save weather settings."),3000);
    } else if (r->generation == WX.generation && WX.enabled) {
        cJSON *now = cJSON_GetObjectItem(o,"current"), *daily = cJSON_GetObjectItem(o,"daily");
        cJSON *t = cJSON_GetObjectItem(now,"temperature_2m"), *code = cJSON_GetObjectItem(now,"weather_code");
        cJSON *lo = cJSON_GetArrayItem(cJSON_GetObjectItem(daily,"temperature_2m_min"),0);
        cJSON *hi = cJSON_GetArrayItem(cJSON_GetObjectItem(daily,"temperature_2m_max"),0);
        WX.fetching = 0;
        WX.ready = temperature(t) && cJSON_IsNumber(code) && code->valueint >= 0 && code->valueint <= 99;
        WX.failed = !WX.ready;
        WX.next = (SDL_GetTicks() + (WX.ready ? 30 : 5)*60000) | 1;
        tex_free(&WX.info.tex);
        if (WX.ready) {
            WX.ndays=0;
            for (int i=0;i<5;i++) {
                cJSON *dt=cJSON_GetArrayItem(cJSON_GetObjectItem(daily,"time"),i);
                cJSON *min=cJSON_GetArrayItem(cJSON_GetObjectItem(daily,"temperature_2m_min"),i);
                cJSON *max=cJSON_GetArrayItem(cJSON_GetObjectItem(daily,"temperature_2m_max"),i);
                cJSON *rain=cJSON_GetArrayItem(cJSON_GetObjectItem(daily,"precipitation_probability_max"),i);
                cJSON *wc=cJSON_GetArrayItem(cJSON_GetObjectItem(daily,"weather_code"),i);
                int y,m,d;
                if (!temperature(min) || !temperature(max) || !cJSON_IsNumber(wc) || !cJSON_IsString(dt) ||
                    sscanf(dt->valuestring,"%4d-%2d-%2d",&y,&m,&d)!=3 || y<1900 || m<1 || m>12 || d<1 || d>31) continue;
                static const int offset[]={0,3,2,5,0,3,5,1,4,6,2,4};
                if (m<3) y--;
                WX.days[WX.ndays++]=(struct Day){lround(min->valuedouble),lround(max->valuedouble),
                    cJSON_IsNumber(rain) && rain->valuedouble>=0 && rain->valuedouble<=100 ? rain->valueint : -1,
                    wc->valueint,(y+y/4-y/100+y/400+offset[m-1]+d)%7};
            }
            WX.temp = lround(t->valuedouble);
            WX.code = code->valueint;
            WX.day = jnum(now,"is_day") != 0;
            WX.range = temperature(lo) && temperature(hi);
            if (WX.range) WX.low = lround(lo->valuedouble), WX.high = lround(hi->valuedouble);
        }
        if (!WX.ready) { S.weather_width=0; S.top_index=TOP_SETTINGS; WX.ndays=0; }
        if (S.sheet.page==PAGE_FORECAST) forecast_open();
        if (S.sheet.page == PAGE_WEATHER) details(S.sheet.index);
    }
    cJSON_Delete(o);
}

/* Resolution-independent artwork for the welcome step and the clock. */
void weather_icon(float x,float y,float size,Uint8 a,int code,int day)
{
    float s = size/100;
    if (code <= 2) {
        float cx = x+(code ? 15 : 0)*s, cy = y-(code ? 14 : 0)*s, r = (code ? 26 : 31)*s;
        if (day) {
            for (int i=0;i<8;i++) {
                float t = .78539816f*i, d = r+9*s;
                r_shape(cx+cosf(t)*d-3*s,cy+sinf(t)*d-3*s,6*s,6*s,3*s,255,213,101,a,0,1,1);
            }
            r_shape(cx-r,cy-r,2*r,2*r,r,255,200,74,a,0,1,.9f);
        } else {
            r_shape(cx-r,cy-r,2*r,2*r,r,218,225,255,a,0,1,1);
            r_shape(cx-r*.38f,cy-r*1.25f,1.58f*r,1.58f*r,.79f*r,60,78,118,a,0,1,1);
        }
        if (!code) return;
    }
    y += (code < 3 ? 9 : code > 3 ? -12 : 0)*s;
    r_shape(x-29*s,y-25*s,50*s,50*s,25*s,238,247,255,a,0,1,1);
    r_shape(x-45*s,y-9*s,90*s,37*s,18.5f*s,238,247,255,a,0,1,1);
    if (code == 45 || code == 48) {
        r_shape(x-35*s,y+36*s,70*s,6*s,3*s,202,219,232,a,0,1,1);
        r_shape(x-22*s,y+48*s,44*s,6*s,3*s,202,219,232,a,0,1,1);
    } else if (code > 3) {
        int snow = (code >= 71 && code <= 77) || code == 85 || code == 86;
        for (int i=-1;i<=1;i++) r_shape(x+(i*22-4)*s,y+36*s,8*s,(snow?8:16)*s,4*s,
            snow ? 245 : 120,212,255,a,0,1,1);
    }
}

void weather_draw(Uint8 alpha, int backdrop)
{
    if (!WX.enabled || !WX.ready || S.cc.t >= 1) return;
    Label *l = &WX.info;
    if (!l->tex || WX.scale != S.large_text) {
        tex_free(&l->tex);
        char line[192];
        text_fmt(line,sizeof line,"%d°  ·  %s",WX.temp,WX.city.name);
        WX.scale = S.large_text;
        l->tex = text_fit(S.f_semi,28+WX.scale*5,25,line,390,&l->w,&l->h);
    }
    float w = l->w+BAR+26, x = weather_right()-w, y = TOP_Y;
    Uint8 a = alpha * (1-fmaxf(0,S.cc.t));
    S.weather_width=(int)w;
    if (S.sheet.page == PAGE_FORECAST) return;
    int selected=S.zone==ZONE_TOP && S.top_index==TOP_WEATHER && !S.cc.open;
    panel(backdrop,x,y,w,BAR,BAR/2,1,S.top_s[TOP_WEATHER],a/255.f);
    if (selected) r_shape(x-5,y-5,w+10,BAR+10,BAR/2+5,255,255,255,a,S.strong_focus ? 6 : 3,1,1);
    weather_icon(x+BAR*.55f,y+BAR*.5f,BAR*.72f,a,WX.code,WX.day);
    draw_text(l->tex,l->w,l->h,x+BAR+4,y+(BAR-l->h)*.5f,a);
}

/* The same four-unit footprint and transform as the quick controls.
 * Only create text on open or on a scheduled weather update. */
static Label forecast[5][4], summary[4];

void forecast_clear(void)
{
    for (int j=0;j<4;j++) {
        tex_free(&summary[j].tex);
        for (int i=0;i<5;i++) tex_free(&forecast[i][j].tex);
    }
}

static void label_make(Label *l,const char *s,int px,int width)
{
    l->tex=text_fit(S.f_semi,px+S.large_text*2,px-3,s,width,&l->w,&l->h);
}

void forecast_open(void)
{
    int refresh = S.sheet.page==PAGE_FORECAST;
    float t=refresh ? S.sheet.t : 0, v=refresh ? S.sheet.tv : 0;
    int folding=refresh && S.sheet.folding, index=refresh ? S.sheet.index : 0;
    char title[224];
    text_fmt(title,sizeof title,"%s · %s",WX.city.name,T("Forecast"));
    sheet_open(title);
    S.sheet.page=PAGE_FORECAST;
    S.sheet.t=S.reduce_motion ? 1 : t;
    S.sheet.tv=v;
    S.sheet.folding=folding;
    char temp[32];
    snprintf(temp,sizeof temp,"%d°",WX.temp);
    label_make(&summary[0],WX.ready ? temp : "–",46,254);
    label_make(&summary[1],WX.city.name,26,254);
    label_make(&summary[2],WX.ready ? conditions() : T("Weather unavailable. Retrying later."),21,254);
    label_make(&summary[3],"Open-Meteo · GeoNames",16,405);
    static const char *const sv[]={"Söndag","Måndag","Tisdag","Onsdag","Torsdag","Fredag","Lördag"};
    static const char *const en[]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
    for (int i=0;i<WX.ndays;i++) {
        struct Day d=WX.days[i];
        const char *day= !i ? T("Today") : (!strcmp(lang_tag(),"sv") ? sv : en)[d.dow];
        char lo[24], hi[24], rain[24];
        snprintf(lo,sizeof lo,"%d°",d.lo);
        snprintf(hi,sizeof hi,"%d°",d.hi);
        if (d.rain<0) strcpy(rain,"–");
        else snprintf(rain,sizeof rain,"%d%%",d.rain);
        Label *l=forecast[i];
        label_make(l,day,23,125);
        label_make(l+1,rain,20,69);
        label_make(l+2,lo,23,60);
        label_make(l+3,hi,24,60);
        SheetItem *it=&S.sheet.it[S.sheet.n++];
        it->act=ACT_CANCEL;
        text_fmt(it->spoken,sizeof it->spoken,"%s, %s, %s, %s",day,lo,hi,rain);
    }
    if (!WX.ndays) sheet_add(T("Back"),ACT_CANCEL,0,0);
    if (index<S.sheet.n) S.sheet.index=index;
}

void forecast_step(float dt,int *anim)
{
    if (S.sheet.folding && (S.reduce_motion || !S.weather_width)) { sheet_close(); return; }
    if (S.reduce_motion) { S.sheet.t=1; S.sheet.tv=0; return; }
    spring(&S.sheet.t,&S.sheet.tv,S.sheet.folding ? 0 : 1,S.sheet.folding ? .30f : .42f,1,dt,anim);
    if (S.sheet.folding && S.sheet.t<.004f) sheet_close();
}

static void ink(Label *l,float x,float cy,Uint8 r,Uint8 g,Uint8 b,Uint8 a)
{
    r_image(l->tex,x,cy-l->h*.5f,l->w,l->h,r,g,b,a,0);
}

void forecast_draw(void)
{
    float t=fminf(1,fmaxf(0,S.sheet.t)), right=weather_right();
    float w=RIGHT-cc_grid_x(), x=right-w, y=TOP_Y;
    float start=WX.ready && S.weather_width ? S.weather_width : w;
    float width=start+(w-start)*t, height=BAR+(WX_HEAD-BAR)*t;
    float left=right-width, radius=BAR*.5f+(44-BAR*.5f)*t;
    float cy=y+height*.5f;
    float fade=smooth01(0,.28f,t);
    Uint8 old=(Uint8)(255*(1-fade)), detail=(Uint8)(255*smooth01(.28f,.83f,t));
    panel(0,left,y,width,height,radius,1,S.top_s[TOP_WEATHER]*(1-fade),1);
    if (old && WX.ready) {
        if (S.zone==ZONE_TOP && S.top_index==TOP_WEATHER)
            r_shape(left-5,y-5,width+10,height+10,radius+5,255,255,255,old,S.strong_focus ? 6 : 3,1,1);
        Label *l=&WX.info;
        if (l->tex) draw_text(l->tex,l->w,l->h,left+BAR+4+70*t,cy-l->h*.5f,old);
    }
    if (WX.ready) weather_icon(left+BAR*.55f+(76-BAR*.55f)*t,cy,
                               BAR*.72f+(104-BAR*.72f)*t,255,WX.code,WX.day);
    if (detail) {
        float tx=left+149, k=height/WX_HEAD;
        ink(summary,tx,cy-38*k,255,255,255,detail);
        ink(summary+1,tx,cy+10*k,255,255,255,detail);
        ink(summary+2,tx,cy+43*k,210,220,232,detail);
    }
    float scale=.76f+.24f*t;
    S.sheet.pw=w*scale; S.sheet.px=right-S.sheet.pw; S.sheet.py=y;
    S.sheet.ph=height+WX_STRIDE*S.sheet.n*scale;
    Uint8 a=(Uint8)(255*cc_fade(t));
    if (!a) return;
    r_transform(scale,(1-scale)*right,y+height);
    y=WX_GAP;
    for (int i=0;i<S.sheet.n;i++,y+=WX_STRIDE) {
        int f=i==S.sheet.index;
        float cy=y+WX_ROW*.5f;
        if (f) {
            r_shape(x,y,w,WX_ROW,WX_ROW/2,246,247,250,a,0,1,1);
            if (S.strong_focus) r_shape(x-4,y-4,w+8,WX_ROW+8,WX_ROW/2+4,255,255,255,a,3,1,1);
        } else {
            panel(0,x,y,w,WX_ROW,WX_ROW/2,1,0,a/255.f);
        }
        if (!WX.ndays) {
            SheetItem *it=&S.sheet.it[0];
            r_image(it->tex,x+(w-it->w)*.5f,cy-it->h*.5f,it->w,it->h,22,25,30,a,0);
            continue;
        }
        Label *l=forecast[i];
        int c=f ? 23 : 255;
        ink(l,x+23,cy,c,c,c,a);
        if (f) r_shape(x+148,cy-22,49,44,22,197,214,230,a,0,1,1);
        weather_icon(x+172,cy,42,a,WX.days[i].code,1);
        ink(l+1,x+240-l[1].w*.5f,cy,f?0:145,f?85:218,f?142:255,a);
        ink(l+2,x+336-l[2].w,cy,c,c,c,S.high_contrast ? a : a*4/5);
        ink(l+3,x+w-23-l[3].w,cy,c,c,c,a);
    }
    ink(summary+3,x+(w-summary[3].w)*.5f,y+11,235,240,246,a);
    r_transform(1,0,0);
}
