/* Only documented presentation fields cross this boundary, in either direction.
 * In particular never serialize the service config, linked accounts or key bindings. */
#include "backup.h"
#include "js.h"
#include "util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

static int small(const cJSON *v) { return cJSON_IsString(v) && strlen(v->valuestring)<256; }

static void fields(cJSON *out,const cJSON *in,const char *keys,char type)
{
    char list[768],*ctx=NULL;
    snprintf(list,sizeof list,"%s",keys);
    for(char *k=strtok_r(list," ",&ctx);k;k=strtok_r(NULL," ",&ctx)) {
        const cJSON *v=js_get(in,k);
        if (!v) continue;
        if (type=='a' && cJSON_IsArray(v) && cJSON_GetArraySize(v)<=256) {
            cJSON *a=cJSON_AddArrayToObject(out,k);
            const cJSON *e;
            cJSON_ArrayForEach(e,v) if (small(e)) cJSON_AddItemToArray(a,cJSON_CreateString(e->valuestring));
        } else if ((type=='s' && small(v)) || (type=='b' && cJSON_IsBool(v)) ||
                   (type=='n' && cJSON_IsNumber(v) && fabs(v->valuedouble)<=10000))
            cJSON_AddItemToObject(out,k,cJSON_Duplicate(v,1));
    }
}

static cJSON *project(const cJSON *src)
{
    cJSON *out=cJSON_CreateObject(), *p=cJSON_AddObjectToObject(out,"prefs");
    const cJSON *in=js_get(src,"prefs"),*w=js_get(in,"weather");
    cJSON_AddNumberToObject(out,"schema",1);
    fields(out,src,"language",'s');
    fields(cJSON_AddObjectToObject(out,"layout"),js_get(src,"layout"),"order hidden",'a');
    fields(p,in,"sounds reduceMotion reduceTransparency ccBlurVideo inputsRow clock24 pixelShift calmColours shelfTurns highContrast showNames strongFocus slowRepeat pointerOff hideHints spoken wrapApps loopShelf",'b');
    fields(p,in,"largeText columns holdMs pointerSpeed dimMinutes offMinutes iconTint wallpaperMinutes dateStyle shelfSeconds saverMode hiddenInputMask",'n');
    fields(p,in,"iconLook iconTint accessibilityPreset topShelfDetails appsWithoutArtwork hdmi1 hdmi2 hdmi3 hdmi4",'s');
    fields(p,in,"hiddenRecommendations ytPriority",'a');
    if (cJSON_IsObject(w)) {
        cJSON *v=cJSON_AddObjectToObject(p,"weather");
        fields(v,w,"enabled",'b');
        fields(v,w,"name admin1 country",'s');
        fields(v,w,"latitude longitude",'n');
    }
    const cJSON *cc=js_get(src,"controlCenter"),*item;
    if (cJSON_IsArray(cc)) {
        cJSON *a=cJSON_AddArrayToObject(out,"controlCenter");
        cJSON_ArrayForEach(item,cc) {
            cJSON *r=cJSON_CreateObject();
            fields(r,item,"id size",'s');
            cJSON_AddItemToArray(a,r);
        }
    }
    return out;
}

static int store(const char *path,cJSON *o)
{
    char *data=cJSON_PrintUnformatted(o);
    int ok=data && strlen(data)<131072 && write_file_durable(path,data,strlen(data),0600)==0;
    free(data);
    return ok;
}

static cJSON *read_backup(const char *path)
{
    int fd=open(path,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if (fd<0) return NULL;
    struct stat st;
    cJSON *in=NULL;
    if (!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>0 && st.st_size<131072) {
        size_t n=st.st_size;
        char *data=calloc(n+1,1);
        if (data && read(fd,data,n)==(ssize_t)n && !memchr(data,0,n))
            in=cJSON_ParseWithOpts(data,NULL,1);
        free(data);
    }
    close(fd);
    return in;
}

int backup_run(int restore)
{
    char path[4096],old[4096];
    const char *dir=config_dir_path();
    if (!dir || strlen(dir)>4000) return 0;
    snprintf(path,sizeof path,"%s/homeplus-backup.json",dir);
    snprintf(old,sizeof old,"%s/homeplus-before-restore.json",dir);
    cJSON *cfg=config_read();
    if (!cfg || config_unread(cfg)) { cJSON_Delete(cfg); return 0; }
    cJSON *safe=project(cfg);
    int ok=0;
    if (!restore) ok=store(path,safe);
    else {
        cJSON *in=read_backup(path), *filtered=project(in);
        if (in && cJSON_Compare(in,filtered,1) && store(old,safe)) {
            cJSON *p=cJSON_GetObjectItemCaseSensitive(cfg,"prefs");
            if (!cJSON_IsObject(p)) { p=cJSON_CreateObject(); js_set(cfg,"prefs",p); }
            const cJSON *e;
            cJSON_ArrayForEach(e,js_get(safe,"prefs")) cJSON_DeleteItemFromObjectCaseSensitive(p,e->string);
            cJSON_ArrayForEach(e,js_get(filtered,"prefs")) js_set(p,e->string,cJSON_Duplicate(e,1));
            const char *keys[]={"layout","language","controlCenter"};
            for (int i=0;i<3;i++) {
                const cJSON *v=js_get(filtered,keys[i]);
                if (v) js_set(cfg,keys[i],cJSON_Duplicate(v,1));
                else cJSON_DeleteItemFromObjectCaseSensitive(cfg,keys[i]);
            }
            ok=config_write(cfg)==0;
        }
        cJSON_Delete(in); cJSON_Delete(filtered);
    }
    cJSON_Delete(safe); cJSON_Delete(cfg);
    return ok;
}
