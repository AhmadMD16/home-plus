/* Exercise the complete command and readback path without a network or real keys. */
#define http_fetch fake_fetch
#define smart_run test_run
#include "../src/smart.c"
#include <assert.h>
#include <unistd.h>
static int previous;
static int wanted, stale, refused, reads, others, posts;
int fake_fetch(const HttpClientReq *req,WorkTask *task,HttpClientResp *out)
{
    char report[160];
    const char *result="false";
    if(strstr(req->url,"/token?")) result="{\"access_token\":\"mock\"}";
    else if(strstr(req->url,"/floor/commands")) {
        assert(!strcmp(req->method,"POST") && ++posts==1);
        assert(strstr(req->body,wanted?"\"value\":true":"\"value\":false"));
        if(previous) {
            char command[96];
            snprintf(command,sizeof command,"\"code\":\"bright_value_v2\",\"value\":%d}",wanted*10);
            assert(strstr(req->body,command));
        }
        result=refused?"false":"true";
    } else if(strstr(req->url,"/floor/status")) {
        int on=++reads<=stale ? !wanted:wanted;
        result=on?"[{\"code\":\"switch_led\",\"value\":true}]":"[{\"code\":\"switch_led\",\"value\":false}]";
        if(previous) {
            snprintf(report,sizeof report,"[{\"code\":\"switch_led\",\"value\":true},{\"code\":\"bright_value_v2\",\"value\":%d}]",10*(reads<=stale?previous:wanted));
            result=report;
        }
    } else {
        assert(strstr(req->url,"/other/status") && ++others==1);
        result="[{\"code\":\"switch_1\",\"value\":true}]";
    }
    out->status=200;
    out->body=malloc(256);
    snprintf(out->body,256,"{\"success\":true,\"result\":%s}",result);
    return 0;
}
static void check(const char *path,int mode,int v,int old,int reject,int expected,int n)
{
    wanted=v; stale=old; refused=reject; reads=others=posts=0;
    cJSON *in=cJSON_CreateObject();
    cJSON_AddNumberToObject(in,"mode",mode);
    cJSON_AddNumberToObject(in,"slot",1);
    cJSON_AddNumberToObject(in,"value",v);
    cJSON *reply=test_run(NULL,path,in);
    const cJSON *devices=js_get(reply,"devices");
    assert(cJSON_GetArraySize(devices)==2);
    assert(js_int(cJSON_GetArrayItem(devices,0),"on")==1);
    assert(js_int(cJSON_GetArrayItem(devices,1),"on")==expected);
    assert(js_int(reply,"failed")== (reject || expected<0));
    assert(posts==mode && reads==n && others==1);
    cJSON_Delete(reply); cJSON_Delete(in);
}
static void dim(const char *path,int from,int to,int lag,int reject,int expected,int n)
{
    previous=from; wanted=to; stale=lag; refused=reject; reads=others=posts=0;
    cJSON *in=cJSON_Parse("{\"mode\":2,\"slot\":1}");
    cJSON_AddNumberToObject(in,"value",to);
    cJSON *reply=test_run(NULL,path,in);
    const cJSON *lamp=cJSON_GetArrayItem(js_get(reply,"devices"),1);
    assert(lamp && js_int(lamp,"on")== (expected?1:-1));
    assert(js_int(lamp,"level")==expected);
    assert(js_int(reply,"failed")== (reject || !expected));
    assert(posts==1 && reads==n && others==1);
    cJSON_Delete(reply); cJSON_Delete(in);
}
int main(void)
{
    char path[]="/tmp/homeplus-lamp-XXXXXX";
    int fd=mkstemp(path); assert(fd>=0);
    FILE *f=fdopen(fd,"w"); assert(f);
    fputs("{\"region\":\"eu\",\"client\":\"mock\",\"secret\":\"mock\",\"rooms\":[{\"name\":\"Room\",\"devices\":["
          "{\"id\":\"other\",\"name\":\"Plug\",\"type\":\"plug\"},{\"id\":\"floor\",\"name\":\"Golvlampa\",\"dim\":true,\"type\":\"light\"}]}]}",f);
    fclose(f);
    check(path,0,0,0,0,0,1);
    check(path,1,1,0,0,1,1);
    check(path,1,1,2,0,1,3);
    check(path,1,0,1,0,0,2);
    check(path,1,1,8,1,0,1);
    check(path,1,1,8,0,-1,4);
    dim(path,100,90,1,0,90,2);
    dim(path,90,80,2,0,80,3);
    dim(path,80,100,0,0,100,1);
    dim(path,100,1,1,0,1,2);
    dim(path,90,80,9,1,90,1);
    dim(path,90,80,9,0,0,4);
    unlink(path);
    puts("smart: six switch and six dimming cases passed");
    return 0;
}
