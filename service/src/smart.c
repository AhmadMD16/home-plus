/* Only local configuration chooses devices and command codes. No credentials in API replies. */
#include "smart.h"
#include "js.h"
#include "util.h"
#include "http_client.h"
#include <openssl/hmac.h>
#include <openssl/sha.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <errno.h>
#include <time.h>

typedef struct {
    const char *host,*key,*secret;
    char token[256];
    int64_t end;
    WorkTask *task;
    int err;
} Cloud;
static int word(const char *s) {
    return *s && strlen(s)<=96 && strspn(s,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==strlen(s);
}
static cJSON *call(Cloud *c,const char *path,const char *body) {
    int64_t now=clock_now_ms(), left=c->end-now;
    if(left<100 || work_is_cancelled(c->task)) return NULL;
    char url[384],stamp[32],hash[65],sign[65],msg[1024];
    unsigned char raw[32];
    snprintf(url,sizeof url,"https://%s%s",c->host,path);
    snprintf(stamp,sizeof stamp,"%lld",(long long)now);
    SHA256((const unsigned char*)(body?body:""),body?strlen(body):0,raw);
    for(int i=0;i<32;i++) snprintf(hash+i*2,3,"%02x",raw[i]);
    int n=snprintf(msg,sizeof msg,"%s%s%s%s\n%s\n\n%s",c->key,c->token,stamp,body?"POST":"GET",hash,path);
    unsigned int len=0;
    if(n<0 || (size_t)n>=sizeof msg || !HMAC(EVP_sha256(),c->secret,strlen(c->secret),(unsigned char*)msg,n,raw,&len) || len!=32) return NULL;
    for(int i=0;i<32;i++) snprintf(sign+i*2,3,"%02X",raw[i]);
    HttpClientHeader headers[]={{"client_id",c->key},{"sign",sign},{"t",stamp},{"sign_method","HMAC-SHA256"},{"access_token",c->token}};
    HttpClientReq req={.method=body?"POST":"GET",.url=url,.headers=headers,.nheaders=c->token[0]?5:4,
        .body=body,.body_len=body?strlen(body):0,.content_type="application/json",.block_local=1,
        .timeout_ms=3000,.deadline_ms=left<4500?(int)left:4500,.max_body_bytes=65536};
    HttpClientResp res={0};
    cJSON *o=NULL,*r=NULL;
    if(!http_fetch(&req,c->task,&res) && res.status==200 && res.body) o=cJSON_Parse(res.body);
    if(cJSON_IsTrue(js_get(o,"success"))) r=cJSON_DetachItemFromObject(o,"result");
    else if(o) c->err=(int)js_int(o,"code");
    cJSON_Delete(o); http_client_resp_free(&res);
    return r;
}
static const char *power(const cJSON *d) {
    const char *s=js_str(d,"power");
    return *s?s:!strcmp(js_str(d,"type"),"light")?"switch_led":"switch_1";
}
static int send_device(Cloud *c,const cJSON *d,int mode,int v) {
    char path[192];
    snprintf(path,sizeof path,"/v1.0/iot-03/devices/%s/commands",js_str(d,"id"));
    cJSON *o=cJSON_CreateObject(),*a=cJSON_AddArrayToObject(o,"commands");
    cJSON *b=cJSON_CreateObject(); cJSON_AddItemToArray(a,b);
    cJSON_AddStringToObject(b,"code",power(d)); cJSON_AddBoolToObject(b,"value",v>0 || mode==3);
    if(mode==2 || mode==3) {
        if (cJSON_IsTrue(js_get(d,"rgb"))) {
            b=cJSON_CreateObject(); cJSON_AddItemToArray(a,b);
            cJSON_AddStringToObject(b,"code","work_mode"); cJSON_AddStringToObject(b,"value",mode==2?"white":"colour");
        }
        b=cJSON_CreateObject(); cJSON_AddItemToArray(a,b);
        if(mode==2) {
            cJSON_AddStringToObject(b,"code","bright_value_v2"); cJSON_AddNumberToObject(b,"value",v*10);
        } else {
            cJSON_AddStringToObject(b,"code","colour_data_v2");
            cJSON *hsv=cJSON_AddObjectToObject(b,"value");
            cJSON_AddNumberToObject(hsv,"h",v); cJSON_AddNumberToObject(hsv,"s",900); cJSON_AddNumberToObject(hsv,"v",650);
        }
    }
    char *data=cJSON_PrintUnformatted(o);
    cJSON *res=data?call(c,path,data):NULL;
    int ok=cJSON_IsTrue(res);
    cJSON_Delete(res);free(data);cJSON_Delete(o);return ok;
}
static int read_device(Cloud *c,const cJSON *d,int *level) {
    char url[192];
    snprintf(url,sizeof url,"/v1.0/iot-03/devices/%s/status",js_str(d,"id"));
    cJSON *list=call(c,url,NULL),*p;
    int on=-1;
    cJSON_ArrayForEach(p,list) {
        const char *key=js_str(p,"code");
        if(!strcmp(key,power(d)) && cJSON_IsBool(js_get(p,"value"))) on=cJSON_IsTrue(js_get(p,"value"));
        if(!strcmp(key,"bright_value_v2")) *level=js_int(p,"value")/10;
    }
    cJSON_Delete(list);
    return on;
}

/* A successful POST acknowledges dispatch. The device report can lag behind.
 * Finish reading the room before retrying only the selected device. This runs
 * on the existing worker, never on the event loop. Never replay a command. */
static void confirm_device(Cloud *c,const cJSON *d,cJSON *item,int wanted,int brightness) {
    cJSON *state=cJSON_GetObjectItem(item,"on");
    int level=js_int(item,"level");
    /* Power may already be on while the reported brightness is still old.
     * Zero means a switch command, since dimming only accepts 1..100. */
    if(!state || (state->valueint==wanted && (!brightness || level==brightness))) return;
    for(int pause=200;pause<=800;pause*=2) {
        if(work_is_cancelled(c->task) || c->end-clock_now_ms()<pause+100) break;
        struct timespec delay={0,pause*1000000L};
        nanosleep(&delay,NULL);
        if(brightness) level=0; /* Require both values in the same report. */
        int on=read_device(c,d,&level);
        if(on==wanted && (!brightness || level==brightness)) {
            cJSON_SetNumberValue(state,on);
            cJSON_SetNumberValue(cJSON_GetObjectItem(item,"level"),level);
            return;
        }
    }
    /* No trustworthy confirmation. Use the existing unknown state and refresh
     * action instead of presenting the old value or claiming success. */
    cJSON_SetNumberValue(state,-1);
    if(brightness) cJSON_SetNumberValue(cJSON_GetObjectItem(item,"level"),0);
}

static cJSON *error_code(int code) {
    cJSON *o=cJSON_CreateObject(); cJSON_AddNumberToObject(o,"error",code);return o;
}
cJSON *smart_run(WorkTask *task,const char *path,const cJSON *in) {
    struct stat st;
    if(lstat(path,&st)) return error_code(errno==ENOENT?-1:-2);
    if(!S_ISREG(st.st_mode) || (st.st_mode&077)) return error_code(-2);
    char *raw=read_file_all(path,32768,NULL);
    cJSON *cfg=raw?cJSON_Parse(raw):NULL,*out=NULL;
    free(raw);
    const char *region=js_str(cfg,"region");
    Cloud c={.key=js_str(cfg,"client"),.secret=js_str(cfg,"secret"),.task=task,.end=clock_now_ms()+16000};
    c.host=!strcmp(region,"eu")?"openapi.tuyaeu.com":!strcmp(region,"eu-w")?"openapi-weaz.tuyaeu.com":NULL;
    int room=js_int(in,"room"),slot=js_int(in,"slot"),mode=js_int(in,"mode"),v=js_int(in,"value");
    const cJSON *rooms=js_get(cfg,"rooms"),*r=cJSON_GetArrayItem(rooms,room),*ds=js_get(r,"devices"),*d;
    int count=cJSON_GetArraySize(ds),nr=cJSON_GetArraySize(rooms);
    if(!c.host || !word(c.key) || !word(c.secret) || !cJSON_IsArray(rooms) || !cJSON_IsArray(ds) ||
       !*js_str(r,"name") || nr>20 || count<1 || count>5 || mode<0 || mode==4 || mode>5 || room<0 ||
       (mode && mode<=3 && (slot<0 || slot>=count))) goto done;
    cJSON_ArrayForEach(d,ds) {
        if(!word(js_str(d,"id")) || !word(power(d)) || !*js_str(d,"name")) goto done;
    }
    d=cJSON_GetArrayItem(ds,slot);
    if((mode==1 && v!=0 && v!=1) || (mode==2 && (v<1 || v>100 || !cJSON_IsTrue(js_get(d,"dim")))) ||
       (mode==3 && (v<0 || v>360 || !cJSON_IsTrue(js_get(d,"rgb"))))) goto done;
    cJSON *token=call(&c,"/v1.0/token?grant_type=1",NULL);
    const char *access=js_str(token,"access_token");
    if (*access && strlen(access)<sizeof c.token && !strpbrk(access,"\r\n")) strcpy(c.token,access);
    cJSON_Delete(token);
    if(!*c.token) { out=error_code(c.err?c.err:-3); goto done; }
    int failed=0,sent=0;
    if(mode>=1 && mode<=3) { sent++; failed=!send_device(&c,d,mode,v); }
    if(mode==5) cJSON_ArrayForEach(d,ds) {
        if(strcmp(js_str(d,"type"),"light")) continue;
        sent++; if(!send_device(&c,d,1,0)) failed++;
    }
    out=cJSON_CreateObject();
    cJSON_AddNumberToObject(out,"rooms",nr);cJSON_AddStringToObject(out,"name",js_str(r,"name"));
    cJSON_AddNumberToObject(out,"failed",failed || (mode && !sent));
    cJSON *a=cJSON_AddArrayToObject(out,"devices");
    cJSON_ArrayForEach(d,ds) {
        cJSON *item=cJSON_CreateObject();
        int level=0,on=read_device(&c,d,&level);
        cJSON_AddItemToArray(a,item);
        cJSON_AddStringToObject(item,"name",js_str(d,"name"));cJSON_AddStringToObject(item,"type",js_str(d,"type"));
        cJSON_AddNumberToObject(item,"on",on);cJSON_AddNumberToObject(item,"level",level);
        cJSON_AddNumberToObject(item,"dim",cJSON_IsTrue(js_get(d,"dim")));cJSON_AddNumberToObject(item,"rgb",cJSON_IsTrue(js_get(d,"rgb")));
    }
    if((mode==1 || mode==2) && !failed) {
        cJSON *item=cJSON_GetArrayItem(a,slot);
        confirm_device(&c,cJSON_GetArrayItem(ds,slot),item,mode==2?1:v,mode==2?v:0);
        if(js_int(item,"on")<0) cJSON_SetNumberValue(cJSON_GetObjectItem(out,"failed"),1);
    }
    cJSON_AddNumberToObject(out,"code",c.err);
done:
    cJSON_Delete(cfg);
    return out?out:error_code(-2);
}
