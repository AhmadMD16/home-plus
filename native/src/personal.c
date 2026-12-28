/* Local presentation choices. No extra start-up requests, timers or account data. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home.h"

static struct {
    int row, serial, page, pending, n;
    struct { char id[32], name[184]; int selected; } channel[200];
} menu;

void personal_date(char *buf,size_t cap,int y,int m,int d,int dow,int style)
{
    static const char *const months[][12]={{"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"},
        {"jan","feb","mar","apr","maj","jun","jul","aug","sep","okt","nov","dec"}};
    static const char *const days[][7]={{"Sun","Mon","Tue","Wed","Thu","Fri","Sat"},{"Sön","Mån","Tis","Ons","Tor","Fre","Lör"}};
    int sv=!strcmp(lang_tag(),"sv");
    if (m<1 || m>12 || dow<0 || dow>6) { *buf=0; return; }
    if (style==3) snprintf(buf,cap,"%04d-%02d-%02d",y,m,d);
    else if (style==4) snprintf(buf,cap,"%s",days[sv][dow]);
    else snprintf(buf,cap,"%s%s%d %s",style==2 ? days[sv][dow] : "",style==2 ? " " : "",d,months[sv][m-1]);
}

void personal_idle(void)
{
    /* The existing black layer remains underneath even when the TV declines. */
    if (S.saver==1) net_post("/api/control","{\"action\":\"screenOff\"}",0);
    if (S.saver==2) net_post("/api/control","{\"action\":\"screenSaver\"}",0);
}

static int option(cJSON *o,const char *name,int max)
{
    double x=jnum(o,name);
    return x>=0 && x<=max ? (int)x : 0;
}

void personal_read(cJSON *o)
{
    S.hidden_inputs=option(o,"hiddenInputMask",31);
    S.wrap_apps=cJSON_IsTrue(cJSON_GetObjectItem(o,"wrapApps"));
    S.stop_last=cJSON_IsFalse(cJSON_GetObjectItem(o,"loopShelf"));
    S.fast_shelf=jnum(o,"shelfSeconds")==5;
    S.saver=option(o,"saverMode",2);
    int date=option(o,"dateStyle",3);
    if (date!=S.date_style) S.date_style=date,S.clock_min=-1;
    for (int i=0;i<4;i++) {
        char k[]="hdmi1"; k[4]+=i;
        text_fmt(S.ports[i],sizeof S.ports[i],"%s",jstr(o,k));
    }
}

enum { EXPORT=51, CONFIRM, RESTORE, PRIORITY, PREV, NEXT, APPLY, PORT=100, SHOW_INPUT=110, CHANNEL=200 };
#define PER_PAGE 40
static void channels(int index)
{
    sheet_open(T("YouTube favourites"));
    S.sheet.page=PAGE_CHANNELS;
    S.sheet.parent=PAGE_ACCOUNTS;
    S.sheet.parent_index=menu.row;
    S.sheet.wide=1;
    if (menu.n<=0) sheet_body(menu.n<0 ? T("Loading…") : T("Sign in and open YouTube recommendations to load subscriptions."));
    else {
        sheet_body(T("Select channels, then save. Other channels stay in the list."));
        sheet_add(T("Save favourites"),ACT_MORE,APPLY,0);
        if (menu.page) sheet_add(T("Previous page"),ACT_MORE,PREV,0);
        if ((menu.page+1)*PER_PAGE<menu.n) sheet_add(T("Next page"),ACT_MORE,NEXT,0);
        for (int i=menu.page*PER_PAGE;i<menu.n && i<(menu.page+1)*PER_PAGE;i++) {
            sheet_add(menu.channel[i].name,ACT_MORE,CHANNEL+i,0);
            S.sheet.it[S.sheet.n-1].check=menu.channel[i].selected;
        }
    }
    sheet_add(T("Back"),ACT_UP,0,0);
    S.sheet.index=index>=0 && index<S.sheet.n ? index : 0;
}

void personal_page(int page,int index)
{
    if (page==PAGE_CHANNELS) { channels(index); return; }
    if (page == PAGE_VISIBLE_INPUTS) {
        sheet_open(T("Inputs on Home"));
        S.sheet.page=page;
        S.sheet.parent=PAGE_DISPLAY;
        S.sheet.parent_index=menu.row;
        S.sheet.wide=1;
        sheet_body(S.inputs_off ? T("Turn on Inputs Row to see your selections.") :
            T("Checked inputs appear when connected. OK changes visibility only on Home."));
        for (int i=0;i<=4;i++) {
            char label[256], id[32];
            if (!i) snprintf(label,sizeof label,"%s",T("Live TV"));
            else {
                snprintf(id,sizeof id,"com.webos.app.hdmi%d",i);
                App *a=app_by_id(id);
                const char *name=S.ports[i-1][0] ? S.ports[i-1] : a ? a->device[0] ? a->device : a->title : "";
                snprintf(label,sizeof label,"HDMI %d",i);
                if (*name && strcmp(name,label)) snprintf(label,sizeof label,"HDMI %d   ·   %s",i,name);
            }
            sheet_add_choice(label,ACT_MORE,SHOW_INPUT+i,NULL,!(S.hidden_inputs & (1u<<i)));
        }
        sheet_add(T("Back"),ACT_UP,0,0);
        S.sheet.index=index>=0 && index<S.sheet.n ? index : 0;
        return;
    }
    sheet_open(page==PAGE_PORTS ? T("HDMI names") : T("Backup and restore"));
    S.sheet.page=page;
    S.sheet.parent=PAGE_GENERAL;
    S.sheet.parent_index=menu.row;
    S.sheet.wide=1;
    if (page==PAGE_PORTS) {
        sheet_body(T("Save an empty name to use the original label."));
        for (int i=0;i<4;i++) {
            char label[144];
            snprintf(label,sizeof label,"HDMI %d   ·   %s",i+1,S.ports[i][0] ? S.ports[i] : T("Default"));
            sheet_add(label,ACT_MORE,PORT+i,0);
        }
    } else if (page==PAGE_BACKUP) {
        sheet_body(T("Local file in the Home+ folder. Export replaces the previous copy."));
        sheet_body(T("homeplus-backup.json"));
        sheet_add(T("Export settings"),ACT_MORE,EXPORT,0);
        sheet_add(T("Import settings"),ACT_MORE,CONFIRM,0);
    } else {
        S.sheet.parent=PAGE_BACKUP;
        S.sheet.parent_index=1;
        sheet_body(T("Replace your layout and preferences? Your accounts stay signed in."));
        sheet_add(T("Cancel"),ACT_UP,0,0);
        sheet_add(T("Restore backup"),ACT_MORE,RESTORE,1);
        return;
    }
    sheet_add(T("Back"),ACT_UP,0,0);
    S.sheet.index=index>=0 && index<S.sheet.n ? index : 0;
}

static void save(cJSON *o,int tag,int index)
{
    char *data=cJSON_PrintUnformatted(o);
    if (data) {
        menu.pending=1;
        net_post_for("/api/prefs",data,tag,index,0);
        free(data);
    }
    cJSON_Delete(o);
}

void hdmi_save(int port,const char *name)
{
    if (menu.pending || port<0 || port>=4) return;
    char key[]="hdmi1"; key[4]+=port;
    cJSON *o=cJSON_CreateObject();
    cJSON_AddStringToObject(o,key,name);
    save(o,TAG_HDMI,port);
}

void personal_action(Action a,int arg)
{
    if (menu.pending) return;
    if (a!=ACT_MORE) {
        cJSON *o=cJSON_CreateObject();
        int dir=arg<0 ? -1 : 1;
        if (a==ACT_WRAP) cJSON_AddBoolToObject(o,"wrapApps",!S.wrap_apps);
        if (a==ACT_DATE) cJSON_AddNumberToObject(o,"dateStyle",(S.date_style+4+dir)%4);
        if (a==ACT_SAVER) cJSON_AddNumberToObject(o,"saverMode",(S.saver+3+dir)%3);
        if (a==ACT_LOOP) cJSON_AddBoolToObject(o,"loopShelf",S.stop_last);
        if (a==ACT_SHELF) {
            int v=((S.shelf_still ? 0 : S.fast_shelf ? 1 : 2)+3+dir)%3;
            cJSON_AddNumberToObject(o,"shelfSeconds",v==1 ? 5 : 10);
            cJSON_AddBoolToObject(o,"shelfTurns",v!=0);
            cJSON_AddStringToObject(o,"accessibilityPreset","custom");
        }
        save(o,TAG_MORE,0);
    } else if (arg==PAGE_CHANNELS || arg==PAGE_BACKUP || arg==PAGE_PORTS || arg==PAGE_VISIBLE_INPUTS) {
        menu.row=S.sheet.index;
        if (arg==PAGE_CHANNELS) {
            menu.n=-1; menu.page=0;
            net_get_json("/api/youtube/channels",TAG_CHANNELS,0,++menu.serial);
        }
        personal_page(arg,0);
    } else if (arg>=SHOW_INPUT && arg<SHOW_INPUT+5) {
        cJSON *o=cJSON_CreateObject();
        cJSON_AddNumberToObject(o,"hiddenInputMask",S.hidden_inputs ^ (1u<<(arg-SHOW_INPUT)));
        save(o,TAG_MORE,SHOW_INPUT);
    } else if (arg==CONFIRM) personal_page(PAGE_IMPORT,0);
    else if (arg==RESTORE || arg==EXPORT) {
        menu.pending=1;
        net_post_for("/api/backup",arg==RESTORE ? "{\"operation\":\"restore\"}" : "{\"operation\":\"export\"}",TAG_BACKUP,arg,0);
    } else if (arg>=CHANNEL && arg-CHANNEL<menu.n) {
        int i=arg-CHANNEL;
        menu.channel[i].selected^=1;
        S.sheet.it[S.sheet.index].check=menu.channel[i].selected;
    } else if (arg>=PORT && arg<PORT+4) hdmi_edit(arg-PORT);
    else if (arg==PREV || arg==NEXT) {
        menu.page+=arg==NEXT ? 1 : -1;
        channels(0);
    } else if (arg==APPLY) {
        cJSON *o=cJSON_CreateObject(), *a=cJSON_AddArrayToObject(o,"ytPriority");
        for (int i=0;i<menu.n;i++) if (menu.channel[i].selected)
            cJSON_AddItemToArray(a,cJSON_CreateString(menu.channel[i].id));
        save(o,TAG_MORE,PRIORITY);
    }
}

void personal_result(Result *r)
{
    if (r->tag!=TAG_CHANNELS) menu.pending=0;
    if (r->tag==TAG_BACKUP) {
        if (S.sheet.page==PAGE_IMPORT) personal_page(PAGE_BACKUP,1);
        toast(r->status!=200 ? T("Check the backup file and try again.") :
              r->index==RESTORE ? T("Restored. Fully restart Home+ now.") : T("Backup saved."),5500);
        return;
    }
    cJSON *o=r->status==200 && r->body ? cJSON_Parse(r->body) : NULL;
    if (r->tag==TAG_CHANNELS) {
        if (S.sheet.page==PAGE_CHANNELS && r->generation==menu.serial) {
            cJSON *v; menu.n=0;
            cJSON_ArrayForEach(v,o) {
                if (menu.n>=200) break;
                int i=menu.n++;
                snprintf(menu.channel[i].id,sizeof menu.channel[i].id,"%s",jstr(v,"id"));
                text_fmt(menu.channel[i].name,sizeof menu.channel[i].name,"%s",jstr(v,"name"));
                menu.channel[i].selected=cJSON_IsTrue(cJSON_GetObjectItem(v,"selected"));
            }
            channels(0);
        }
    } else if (!cJSON_IsObject(o)) toast(T("Could not save settings."),3000);
    else {
        personal_read(o);
        S.shelf_still=cJSON_IsFalse(cJSON_GetObjectItem(o,"shelfTurns"));
        S.rail_next=0;
        if (r->tag==TAG_MORE && r->index==SHOW_INPUT) {
            inputs_rebuild();
            if (S.sheet.page==PAGE_VISIBLE_INPUTS)
                for (int i=0;i<5;i++) S.sheet.it[i].check=!(S.hidden_inputs & (1u<<i));
        } else if (r->tag==TAG_HDMI) {
            apps_ask(); cc_ask(1);
            if (S.sheet.page==PAGE_CITY) personal_page(PAGE_PORTS,r->index);
        } else if (r->index==PRIORITY) {
            App *yt=app_by_id("youtube.leanback.v4");
            if (yt && yt->feat_subs) featured_request(yt);
            if (S.sheet.page==PAGE_CHANNELS) settings_page(PAGE_ACCOUNTS,menu.row);
            toast(T("Favourites saved."),2200);
        } else if (S.sheet.open && S.sheet.split)
            settings_page(S.sheet.page,S.sheet.side ? S.sheet.cat : S.sheet.index);
    }
    cJSON_Delete(o);
}
