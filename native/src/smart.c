/* Smart Life. Network traffic only on open, room change or explicit commands. */
#include "home.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct { char name[96]; int light,fan,on,level,dim,rgb; } Device;
typedef struct { float x,y,w,h; int icon; } Card;
static struct {
    Device d[5];
    int n,room,rooms,demo,busy,serial,edit,hue,error,failed,arrow,drag;
    char name[96];
    Card cards[9];
    Tex *icons[7],*note;
    int nw,nh;
} Hm;
static const int glyphs[]={ICON_HOME,ICON_BRIGHTNESS,ICON_ENERGY,ICON_AMBIENT,ICON_TIMER,ICON_POWER,ICON_PICTURE};
static const char *colors[]={"Röd","Orange","Gul","Grön","Turkos","Blå","Lila","Rosa"};
static const int hues[]={0,30,55,120,175,225,270,325};
#define WIDTH 558
static float left_edge(void) { return fminf(RIGHT-WIDTH,smart_x()+(SMART_W-WIDTH)*.5f); }
static float top_edge(void) { return TOP_Y+BAR+21; }
void smart_bar(Uint8 alpha,int backdrop)
{
    static Tex *icon,*title;
    static int w,h;
    if(S.cc.t>=1) return;
    Uint8 a=alpha*(1-fmaxf(0,S.cc.t));
    float x=smart_x(),y=TOP_Y;
    int f=S.zone==ZONE_TOP && S.top_index==TOP_SMART && !S.cc.open;
    panel(backdrop,x,y,SMART_W,BAR,BAR/2,1,S.top_s[TOP_SMART],a/255.f);
    if(backdrop) return;
    if(!icon) icon=gfx_icon(ICON_HOME,64);
    if(!title) title=text_fit(S.f_semi,25,20,T("Smarta hem"),146,&w,&h);
    if(f) r_shape(x,y,SMART_W,BAR,BAR/2,246,247,250,a,0,1,1);
    int c=f?22:255;
    r_image(icon,x+18,y+BAR/2-15,30,30,c,c,c,a,0);
    r_image(title,x+58,y+(BAR-h)*.5f,w,h,c,c,c,a,0);
}
void smart_clear(void)
{
    Hm.drag=0; Hm.serial++;
    for(int i=0;i<7;i++) tex_free(&Hm.icons[i]);
    tex_free(&Hm.note);
}
static void card(int i,int col,float y,float height,int icon,const char *label,const char *value)
{
    /* Only the room glyph is visible while waiting. Share each device
     * glyph across cards and prepare it only if the room uses it. */
    if (!Hm.icons[icon]) Hm.icons[icon]=gfx_icon(glyphs[icon],72);
    Card *b=Hm.cards+i;
    *b=(Card){col==1?286:0,y,col<0?WIDTH:272,height,icon};
    SheetItem *it=S.sheet.it+i;
    tex_free(&it->tex);tex_free(&it->val);it->vw=it->vh=0;
    it->tex=text_fit(S.f_semi,i==1?29:25,18,label,col<0?320:196,&it->w,&it->h);
    if(*value) it->val=text_fit(S.f_medium,22,17,value,182,&it->vw,&it->vh);
    text_fmt(it->spoken,sizeof it->spoken,"%s %s",label,value);
    if(i>=S.sheet.n) S.sheet.n=i+1;
}
static void layout(void)
{
    char line[160]="";
    if(!Hm.n) {
        card(0,-1,0,80,0,Hm.busy?"Ansluter…":"Försök igen","");
        if(Hm.error==-2) strcpy(line,"Kontrollera smart-life.json och filskyddet");
        else if(Hm.error) snprintf(line,sizeof line,"Tuya svarade inte • Kod %d",Hm.error);
    } else {
        char room[142];
        snprintf(room,sizeof room,Hm.rooms>1?"‹    %s    ›":"%s",Hm.name);
        card(0,-1,0,62,0,room,"");
        for(int i=0;i<Hm.n;i++) {
            Device *d=Hm.d+i;
            char state[48];
            strcpy(state,d->on<0?"Okänd":d->on?"På":"Av");
            if(!i && Hm.edit) snprintf(state,sizeof state,"%d %% · OK",Hm.edit);
            else if(d->on>0 && d->dim && d->level) snprintf(state,sizeof state,"%d %%",d->level);
            card(i+1,i?(i-1)%2:-1,i?198+103*((i-1)/2):75,i?90:110,d->light?1:d->fan?3:2,d->name,state);
        }
        float y=198+103*(Hm.n/2);
        int paired=Hm.n%2==0;
        if(paired) y-=103;
        card(6,paired?1:-1,y,paired?90:76,5,"Släck allt","");
        if(Hm.d[0].rgb) card(7,-1,y+(paired?103:89),69,6,"‹   Färg   ›",colors[Hm.hue]);
        if(Hm.demo) strcpy(line,"Demo · Smart Life är inte anslutet");
        else if(Hm.failed) strcpy(line,"Kontrollera enheterna · OK på rum uppdaterar");
        else if(Hm.edit) strcpy(line,"OK sparar ljusstyrkan");
        else if(S.sheet.index==7) strcpy(line,"←  Välj färg  →     OK aktiverar");
        else if(S.sheet.index==1 && Hm.d[0].dim) strcpy(line,"←  Dimra  →     OK tänder eller släcker");
        else strcpy(line,"OK på rumsnamnet uppdaterar");
    }
    if(Hm.busy) strcpy(line,"Hämtar status…");
    tex_free(&Hm.note);
    Hm.note=text_fit(S.f_medium,21,16,line,WIDTH,&Hm.nw,&Hm.nh);
}
static void request(int mode,int value)
{
    char body[128];
    snprintf(body,sizeof body,"{\"room\":%d,\"slot\":%d,\"mode\":%d,\"value\":%d}",Hm.room,mode==3?0:S.sheet.index-1,mode,value);
    /* Show the requested state while the busy note is visible.
     * smart_result replaces this preview with the readback, even on failure. */
    if(mode==1) Hm.d[S.sheet.index-1].on=value;
    if(mode==2) {
        Hm.d[0].on=1;
        Hm.d[0].level=value;
        Hm.edit=0;
    }
    Hm.busy=1;layout();
    net_post_for("/api/smart",body,TAG_SMART,0,++Hm.serial);
}
void smart_open(void)
{
    sheet_open(T("Smarta hem")); S.sheet.page=PAGE_SMART;
    int serial=Hm.serial;
    memset(&Hm,0,sizeof Hm); Hm.serial=serial;
    request(0,0);
}
static void demo(void)
{
    Hm.demo=1;Hm.rooms=2;Hm.n=Hm.room?2:5;
    strcpy(Hm.name,Hm.room?"Sovrum":"Vardagsrum");
    Hm.d[0]=(Device){"Taklampa",1,0,1,65,1,1};
    Hm.d[1]=(Device){"Golvlampa",1,0,1};
    Hm.d[2]=(Device){"TV-belysning",1,0,0};
    Hm.d[3]=(Device){"Vägguttag",0,0,0};
    Hm.d[4]=(Device){"Fläkt",0,1,1};
}
void smart_result(Result *r)
{
    if(S.sheet.page!=PAGE_SMART || r->generation!=Hm.serial) return;
    cJSON *o=r->status==200 && r->body?cJSON_Parse(r->body):NULL;
    int initial=!Hm.n;
    Hm.arrow=0; Hm.busy=Hm.edit=0; Hm.error=o?(int)jnum(o,"error"):-3;
    Hm.failed=o?(int)jnum(o,"failed"):1;
    cJSON *a=cJSON_GetObjectItem(o,"devices");
    int n=cJSON_GetArraySize(a);
    if(Hm.error==-1) demo();
    else if(!Hm.error && n>0 && n<=5) {
        Hm.n=n;Hm.rooms=(int)jnum(o,"rooms");
        text_fmt(Hm.name,sizeof Hm.name,"%s",jstr(o,"name"));
        for(int i=0;i<n;i++) {
            cJSON *p=cJSON_GetArrayItem(a,i);
            Device *d=Hm.d+i;
            text_fmt(d->name,sizeof d->name,"%s",jstr(p,"name"));
            d->light=!strcmp(jstr(p,"type"),"light");d->fan=!strcmp(jstr(p,"type"),"fan");
            d->on=jnum(p,"on");d->dim=jnum(p,"dim");d->level=jnum(p,"level");d->rgb=jnum(p,"rgb");
            if(d->on<0) Hm.failed=1;
        }
    } else { Hm.n=0; if(!Hm.error) Hm.error=-3; }
    cJSON_Delete(o);
    int sel=S.sheet.index;
    for(int i=0;i<S.sheet.n;i++) { tex_free(&S.sheet.it[i].tex);tex_free(&S.sheet.it[i].val); }
    S.sheet.n=0;
    S.sheet.index=!Hm.n?0:initial||sel>6+Hm.d[0].rgb||(sel>Hm.n&&sel<6)?1:sel;
    layout();
}
static void room_change(int delta)
{
    if(Hm.rooms<2) return;
    Hm.room=(Hm.room+delta+Hm.rooms)%Hm.rooms;
    Hm.edit=Hm.hue=0;
    if(Hm.demo) {
        demo();
        for(int i=0;i<S.sheet.n;i++) { tex_free(&S.sheet.it[i].tex);tex_free(&S.sheet.it[i].val); }
        S.sheet.n=0;layout();
    } else request(0,0);
}
void smart_ok(void)
{
    Hm.drag=0;
    if(Hm.busy) return;
    int i=S.sheet.index;
    if(Hm.arrow) {
        int dir=Hm.arrow;Hm.arrow=0;
        smart_key(dir>0?SDLK_RIGHT:SDLK_LEFT);return;
    }
    if(!i) { if(Hm.demo) room_change(1); else request(0,0); return; }
    if(!Hm.n) return;
    int mode=i==6?5:i==7?3:Hm.edit?2:1;
    int value=mode==3?hues[Hm.hue]:mode==2?Hm.edit:mode==1?!Hm.d[i-1].on:0;
    if(mode==1 && Hm.d[i-1].on<0) { request(0,0);return; }
    if(!Hm.demo) { request(mode,value);return; }
    if(mode==1) Hm.d[i-1].on=value;
    else if(mode<=3) { Hm.d[0].on=1;Hm.d[0].level=mode==2?value:65; }
    else for(int j=0;j<Hm.n;j++) if(Hm.d[j].light) {
        Hm.d[j].on=0;
    }
    Hm.edit=0;layout();
}
int smart_key(SDL_Keycode k)
{
    int dx=(k==SDLK_RIGHT)-(k==SDLK_LEFT),dy=(k==SDLK_DOWN)-(k==SDLK_UP);
    if(!dx && !dy) return 0;
    if(Hm.busy || !Hm.n) return 1;
    int i=S.sheet.index;
    Hm.arrow=0;
    if(dx && i==0) { room_change(dx);return 1; }
    if(dx && i==1 && Hm.d[0].dim) {
        int base=Hm.edit?Hm.edit:Hm.d[0].on>0?Hm.d[0].level:0;
        Hm.edit=(int)fmaxf(1,fminf(100,base+dx*5));layout();return 1;
    }
    if(dx && i==7) { Hm.hue=(Hm.hue+dx+8)%8;layout();return 1; }
    int next=i;
    if(dx && i>=2 && i<=5 && ((i%2 && dx<0) || (!(i%2) && dx>0))) next=i+dx;
    if(dy>0) next=i==0?1:i==1?(Hm.n>1?2:6):i<6?(i+2<=Hm.n?i+2:6):Hm.d[0].rgb?7:i;
    if(dy<0) next=i<=1?0:i<4?1:i<6?i-2:i==7?6:Hm.n<2?1:(int)fminf(Hm.n,2*(Hm.n/2)+i%2);
    if(Hm.n%2==0) {
        if(i==Hm.n && dx>0) next=6;
        if(i==6 && dx<0) next=Hm.n;
        if(i==6 && dy<0) next=Hm.n-1;
        if(i==Hm.n && dy>0) next=Hm.d[0].rgb?7:i;
    }
    if(next>Hm.n && next<6) return 1;
    if(next!=i) { S.sheet.index=next;Hm.edit=0;layout(); }
    return 1;
}
static void slider_level(float u)
{
    int level=(int)fmaxf(1,fminf(100,roundf((u-30)*100/(WIDTH-60))));
    if(level!=Hm.edit) { Hm.edit=level;layout(); }
}
int smart_dragging(void) { return Hm.drag && S.sheet.page==PAGE_SMART && S.ptr_press && S.ok_down; }
void smart_drag(int x)
{
    if(smart_dragging() && S.sheet.pw>0 && !Hm.busy && !S.sheet.folding)
        slider_level((x-S.sheet.px)*WIDTH/S.sheet.pw);
}
int smart_hit(int x,int y,int apply)
{
    if(Hm.busy || S.sheet.t<.85f) return 0;
    float sc=S.sheet.pw/WIDTH;
    if(sc<=0) return 0;
    float u=(x-S.sheet.px)/sc,v=(y-S.sheet.py)/sc;
    for(int i=0;i<S.sheet.n;i++) {
        if(i>Hm.n && i<6) continue;
        Card b=Hm.cards[i];
        if(u<b.x || u>b.x+b.w || v<b.y || v>b.y+b.h) continue;
        if(apply) {
            if(S.sheet.index!=i && Hm.edit) { Hm.edit=0;layout(); }
            Hm.arrow=i==0 && Hm.rooms>1 ? (u<WIDTH*.35f?-1:u>WIDTH*.65f?1:0) :
                     i==7 && u<WIDTH*.6f ? (u<WIDTH*.3f?-1:1) : 0;
            S.sheet.index=i;
            /* Hover only changes focus. Only a fresh press captures the slider. */
            if(apply==SMART_PRESS) {
                Hm.drag=i==1 && Hm.d[0].dim && v>b.y+64;
                if(Hm.drag) slider_level(u);
            }
        }
        return 1;
    }
    return 0;
}
void smart_draw(void)
{
    float t=fminf(1,fmaxf(0,S.sheet.t)),sc=.8f+.2f*t;
    float x=left_edge()+WIDTH*(1-sc)*.5f,y=top_edge()-22*(1-t);
    S.sheet.px=x; S.sheet.py=y; S.sheet.pw=WIDTH*sc;
    Card last=Hm.cards[S.sheet.n-1];
    S.sheet.ph=(last.y+last.h+45)*sc;
    Uint8 a=255*cc_fade(t);
    if(!a) return;
    r_transform(sc,x,y);
    for(int i=0;i<S.sheet.n;i++) {
        if(i>Hm.n && i<6) continue;
        Card b=Hm.cards[i]; SheetItem *it=S.sheet.it+i;
        int f=i==S.sheet.index,c=f?24:255;
        float rad=i==1?37:b.h*.5f,cy=b.y+b.h*.5f;
        int lamp=i>=1 && i<=Hm.n && Hm.d[i-1].on>0;
        if(f) r_shape(b.x,b.y,b.w,b.h,rad,246,247,250,a,0,1,1);
        else panel(0,b.x,b.y,b.w,b.h,rad,1,0,a/255.f);
        if(f && S.strong_focus) r_shape(b.x-4,b.y-4,b.w+8,b.h+8,rad+4,255,255,255,a,3,1,1);
        int slider=i==1 && Hm.d[0].dim;
        if(slider) cy-=18;
        float size=i==1?42:32;
        r_image(Hm.icons[b.icon],b.x+19,cy-size/2,size,size,lamp?255:c,lamp?166:c,lamp?49:c,a,0);
        float ty=cy-(it->val && i>1 && i<6?14:0);
        r_image(it->tex,i==0?(WIDTH-it->w)/2:b.x+(i==1?78:62),ty-it->h*.5f,it->w,it->h,c,c,c,a,0);
        if(it->val) r_image(it->val,i==1||i==7?WIDTH-28-it->vw:b.x+62,
            (i==1||i==7?cy:cy+15)-it->vh*.5f,it->vw,it->vh,c,c,c,a,0);
        if(slider) {
            float pct=Hm.edit?Hm.edit:Hm.d[0].on>0?Hm.d[0].level:0;
            float amount=(WIDTH-60)*fminf(1,fmaxf(0,pct/100));
            r_shape(30,b.y+78,WIDTH-60,10,5,157,163,175,a,0,1,1);
            if(amount>0) r_shape(30,b.y+78,amount,10,5,245,152,28,a,0,1,1);
            r_shape(30+amount-11,b.y+72,22,22,11,255,255,255,a,0,1,1);
        }
    }
    draw_text(Hm.note,Hm.nw,Hm.nh,(WIDTH-Hm.nw)/2,last.y+last.h+12,a);
    r_transform(1,0,0);
}
