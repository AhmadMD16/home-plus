/* The HTTP API on 127.0.0.1: the launcher's, the Control Center's over other apps, and LG's key filter's (docs/ARCHITECTURE.md).
 *
 * The service runs as root, and any other app, or a web page through DNS rebinding, could reach 127.0.0.1. So only the
 * launcher may use it: each request needs this start's token, which is written into the launcher's own folder (other
 * apps are jailed and can't read it), and requests from a browser (an Origin header) or for another host are refused. */
#include "backup.h"
#include "smart.h"
#include "state.h"
#include "http_client.h"
#include <math.h>

#include "about.h"
#include "js.h"
#include "service.h"
#include "util.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* ------------------------------------------------------------------ answers */

static void reply(HttpReq *req, int status, cJSON *json) /* takes json */
{
    http_reply_json(req, status, json);
    cJSON_Delete(json);
}

static cJSON *refusal(const char *why)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddFalseToObject(o, "returnValue");
    cJSON_AddStringToObject(o, "errorText", why);
    return o;
}

static void refuse(HttpReq *req, int status, const char *why)
{
    reply(req, status, refusal(why));
}

/* A failure: English in the log, the language in use for the launcher, which shows it */
static cJSON *failure(const char *path, const LangProblem *why)
{
    const char *message = why ? problem_message(why) : "failed";
    char *shown = lang_shown(why);
    log_msg("api error %s %s", path, message ? message : "failed");
    cJSON *o = refusal(shown ? shown : "failed");
    free(shown);
    return o;
}

static void fail(HttpReq *req, LangProblem *why) /* takes why */
{
    reply(req, 500, failure(http_req_raw_pathname(req), why));
    problem_free(why);
}

/* What was asked for (answer), or why it couldn't be done; takes both. (why by its address: what makes the answer sets
 * it, and which of a call's arguments is worked out first is the compiler's choice.) */
static void reply_or_fail(HttpReq *req, cJSON *answer, LangProblem **why)
{
    if (answer) reply(req, 200, answer);
    else fail(req, *why);
}

/* A request answered later, by one of the later_ functions, which end it. The launcher may hang up first: then its
 * answer goes nowhere. */
typedef struct {
    HttpReq *req;
    char *path;
    cJSON *body;     /* what it asked, where the answer still needs it */
    uint64_t frame;  /* a wait for the overlay's next frame, called off with the request */
} Later;

static void later_free(Later *l)
{
    cJSON_Delete(l->body);
    free(l->path);
    free(l);
}

static void on_hung_up(HttpReq *req, void *ctx)
{
    (void)req;
    Later *l = ctx;
    l->req = NULL;
    if (!l->frame) return;
    overlay_cancel_wait(S.overlay, l->frame);
    later_free(l);
}

static Later *later(HttpReq *req)
{
    Later *l = calloc(1, sizeof *l);
    l->req = req;
    l->path = strdup(http_req_raw_pathname(req));
    http_req_hold(req, on_hung_up, l);
    return l;
}

static void later_json(Later *l, int status, cJSON *json) /* takes json */
{
    if (l->req) http_reply_json(l->req, status, json);
    cJSON_Delete(json);
    later_free(l);
}

static void later_fail(Later *l, const LangProblem *why)
{
    later_json(l, 500, failure(l->path, why));
}

static void later_fail_text(Later *l, const char *why)
{
    LangProblem *p = problem_raw(why);
    later_fail(l, p);
    problem_free(p);
}

/* The shapes the parts answer in */
static void on_answer(cJSON *json, void *ctx)
{
    later_json(ctx, 200, json);
}

static void on_reply(int status, cJSON *json, void *ctx)
{
    if (status != 500) {
        later_json(ctx, status, json);
        return;
    }
    later_fail_text(ctx, js_str(json, "errorText"));
    cJSON_Delete(json);
}

static void on_json_or_text(cJSON *json, const char *err, void *ctx)
{
    if (err) {
        cJSON_Delete(json);
        later_fail_text(ctx, err);
    } else {
        later_json(ctx, 200, json);
    }
}

static void on_borrowed_or_text(const cJSON *json, const char *err, void *ctx)
{
    on_json_or_text(err ? NULL : cJSON_Duplicate(json, 1), err, ctx);
}

static void on_apps_json(int err, const cJSON *json, const LangProblem *why, void *ctx)
{
    if (err) later_fail(ctx, why);
    else later_json(ctx, 200, cJSON_Duplicate(json, 1));
}

static void reply_png(HttpReq *req, uint8_t *png, size_t len) /* takes png */
{
    http_reply(req, 200, "image/png", "Cache-Control: no-store\r\n", png, len);
    free(png);
}

/* ------------------------------------------------------------------ routes: body is NULL but for a POST */

static void updates(HttpReq *req, const cJSON *body)
{
    LangProblem *err = NULL;
    if (!body && strcmp(http_req_method(req), "GET")) {
        refuse(req, 405, "Method not allowed");
        return;
    }
    cJSON *state = body ? updates_act(S.updates, body, &err) : updates_state_json(S.updates);
    if (state) reply(req, 200, state);
    else fail(req, err);
}

/* The picture on show, and the name of the album it's from: "" for one with no name, and no "album" for a picture of a
 * phone's */
static cJSON *wallpaper_now(void)
{
    cJSON *o = wallpaper_status(S.wallpaper);
    char *album = immich_album(S.immich);
    if (album) cJSON_AddStringToObject(o, "album", album);
    free(album);
    return o;
}

static void aliases(cJSON *items,const char *key,const char *title)
{
    cJSON *v,*cfg=NULL;
    cJSON_ArrayForEach(v,items) {
        const char *id=js_str(v,key), *prefix="com.webos.app.";
        if (strncmp(id,prefix,strlen(prefix))) continue;
        const char *port=id+strlen(prefix);
        if (strncmp(port,"hdmi",4) || port[4]<'1' || port[4]>'4' || port[5]) continue;
        if (!cfg) cfg=config_read();
        const char *name=js_str(js_get(cfg,"prefs"),port);
        if (*name) js_set(v,title,cJSON_CreateString(name));
    }
    cJSON_Delete(cfg);
}

static void on_apps(int err, const cJSON *list, const LangProblem *why, void *ctx)
{
    if (err) {
        later_fail(ctx, why);
        return;
    }
    cJSON *o = cJSON_CreateObject(), *wall = wallpaper_now();
    cJSON_AddItemToObject(o, "apps", cJSON_Duplicate(list, 1));
    aliases(cJSON_GetObjectItem(o,"apps"),"id","title");
    cJSON_AddStringToObject(o, "wallpaper", js_str(wall, "path"));
    if (js_get(wall, "album")) cJSON_AddStringToObject(o, "wallpaperAlbum", js_str(wall, "album"));
    cJSON_Delete(wall);
    later_json(ctx, 200, o);
}

static void apps(HttpReq *req, const cJSON *body)
{
    apps_list_with_inputs(S.apps, on_apps, later(req));
}

static void continue_watching(HttpReq *req, const cJSON *body)
{
    char *source = http_req_query_param(req, "source");
    if (source && shelf_is_media(source)) shelf_media(source, on_answer, later(req));
    else shelf_continue(on_answer, later(req));
    free(source);
}

static void featured(HttpReq *req, const cJSON *body)
{
    char *app = http_req_query_param(req, "app");
    shelf_featured(app ? app : "", on_answer, later(req));
    free(app);
}

static void on_overlay(cJSON *json, const char *err, void *ctx)
{
    if (!json && !err) {
        json = cJSON_CreateObject();
        cJSON_AddTrueToObject(json, "returnValue");
    }
    on_json_or_text(json, err, ctx);
}

static void overlay(HttpReq *req, const cJSON *body)
{
    Later *l = later(req);
    uint64_t frame = overlay_event(S.overlay, body, on_overlay, l);
    if (frame) l->frame = frame; /* (0: l is answered already, or will be) */
}

static void on_control_state(cJSON *state, const char *err, void *ctx)
{
    aliases(cJSON_GetObjectItem(state,"inputs"),"appId","label");
    on_json_or_text(state, err, ctx);
}

static void on_control_done(cJSON *result, const char *err, void *ctx)
{
    Later *l = ctx;
    cJSON_Delete(result);
    if (err) {
        later_fail_text(l, err);
        return;
    }
    const cJSON *value = js_get(l->body, "value");
    char *text = cJSON_IsString(value) ? strdup(value->valuestring) : value ? cJSON_PrintUnformatted(value) : NULL;
    log_msg("control: %s %s", js_str(l->body, "action"), text ? text : "");
    free(text);
    cJSON *now = cJSON_IsTrue(js_get(l->body, "quick")) ? control_last(S.control) : NULL;
    if (now) { /* the change, at once */
        cJSON_AddTrueToObject(now, "quick");
        on_control_state(now, NULL, l);
        return;
    }
    control_state(S.control, on_control_state, l);
}

/* The Control Center: GET its state (POST {action: "state"} the same), POST {action, value}, answered with the state
 * after it; with quick: true, with the last one known and what the action changed ("quick": true in it: what else
 * changed with it, the caller asks for next) */
static void control(HttpReq *req, const cJSON *body)
{
    Later *l = later(req);
    if (!body || !strcmp(js_str(body, "action"), "state")) {
        control_state(S.control, on_control_state, l);
        return;
    }
    l->body = cJSON_Duplicate(body, 1);
    if (!strcmp(js_str(body, "action"), "input")) home_clear_wake(S.home);
    control_act_body(S.control, l->body, on_control_done, l);
}

static void system_apps(HttpReq *req, const cJSON *body)
{
    apps_system_settings(S.apps, on_apps_json, later(req));
}

static void running(HttpReq *req, const cJSON *body)
{
    apps_running(S.apps, on_apps_json, later(req));
}

static void close_apps(HttpReq *req, const cJSON *body)
{
    apps_close(S.apps, js_str(body, "id"), js_yes(js_get(body, "all")), on_apps_json, later(req));
}

static void remove_app(HttpReq *req, const cJSON *body)
{
    apps_remove(S.apps, js_str(body, "id"), on_apps_json, later(req));
}

static void on_uninstalled(int ok, cJSON *steps, const LangProblem *why, void *ctx)
{
    if (!ok) {
        cJSON_Delete(steps);
        later_fail(ctx, why);
        return;
    }
    cJSON *o = cJSON_CreateObject();
    cJSON_AddTrueToObject(o, "returnValue");
    while (cJSON_GetArraySize(steps)) {
        cJSON *step = cJSON_DetachItemFromArray(steps, 0);
        cJSON_AddItemToObject(o, step->string, step);
    }
    cJSON_Delete(steps);
    later_json(ctx, 200, o);
}

static void uninstall(HttpReq *req, const cJSON *body)
{
    home_uninstall(S.home, on_uninstalled, later(req));
}

static void on_home_state(int ok, cJSON *state, const LangProblem *why, void *ctx)
{
    if (ok) {
        later_json(ctx, 200, state);
        return;
    }
    cJSON_Delete(state);
    later_fail(ctx, why);
}

static void on_home_set(int ok, const LangProblem *why, void *ctx)
{
    if (ok) home_state(S.home, on_home_state, ctx);
    else later_fail(ctx, why);
}

static void home(HttpReq *req, const cJSON *body)
{
    Later *l = later(req);
    if (body) home_set(S.home, body, on_home_set, l);
    else home_state(S.home, on_home_state, l);
}

static void on_settings_state(cJSON *state, const char *err, void *ctx)
{
    if (state) {
        char frame[1200];
        overlay_frame_file(S.overlay, frame, sizeof frame);
        js_set(state, "frame", cJSON_CreateString(frame));
    }
    on_json_or_text(state, err, ctx);
}

static void on_setting(const LangProblem *why, void *ctx)
{
    if (why) later_fail(ctx, why);
    else settings_state(S.settings, on_settings_state, ctx);
}

/* Settings over other apps: its pages; {row, dir} changes one first */
static void settings(HttpReq *req, const cJSON *body)
{
    Later *l = later(req);
    const char *row = js_str(body, "row");
    if (*row) settings_act(S.settings, row, settings_parse_dir(js_get(body, "dir")), on_setting, l);
    else settings_state(S.settings, on_settings_state, l);
}

static void events(HttpReq *req, const cJSON *body)
{
    events_handle_poll(S.events, req);
}

/* ------------------------------------------------------------------ the remote's Settings and Input keys */

/* The Settings key: Home+'s Control Center; the Input key: its inputs, on their own. In front of Home+ the launcher
 * opens its own; over anything else it's a system UI that LG's compositor runs (native/qml/), as it runs LG's Quick
 * Settings, so the video underneath keeps playing. LG's Quick Settings (or Input picker) if that can't open. The Input
 * key again, while it's open, turns it to its inputs, or closes it if they're on show; it's asked of the open panel,
 * which keeps its frames. */
static void later_opened(Later *l, const char *what)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "opened", what);
    later_json(l, 200, o);
}

static void on_home_opened(const cJSON *payload, void *ctx)
{
    if (js_yes(js_get(payload, "returnValue"))) later_opened(ctx, "home");
    else later_fail(ctx, NULL);
}

static void on_quick_settings(const cJSON *payload, void *ctx)
{
    later_opened(ctx, "quickSettings");
}

static void on_input_picker(const cJSON *payload, void *ctx)
{
    later_opened(ctx, "inputPicker");
}

static void on_asked_again(const char *err, void *ctx)
{
    if (err) later_fail_text(ctx, err);
    else later_opened(ctx, "overlay");
}

static void on_overlay_open(int open, const char *err, void *ctx)
{
    Later *l = ctx;
    if (!err) {
        later_opened(l, open ? "overlay" : "nothing"); /* (nothing: another app came to the front) */
        return;
    }
    log_msg("control center overlay: %s", err);
    if (!strcmp(js_str(l->body, "key"), "input")) home_input_picker(S.home, on_input_picker, l);
    else home_quick_settings(S.home, on_quick_settings, l);
}

static void remote_key(HttpReq *req, const cJSON *body)
{
    const char *key = js_str(body, "key");
    int input = !strcmp(key, "input");
    if (!strcmp(key, "home")) { /* (LG Input Hook's bind: the key filter opens Home+ itself) */
        home_open(S.home, on_home_opened, later(req));
        return;
    }
    if (!input && strcmp(key, "settings")) {
        char why[256];
        snprintf(why, sizeof why, "not a key Home+ handles: %s", key);
        fail(req, problem_raw(why));
        return;
    }
    Later *l = later(req);
    home_reload_guard_asked(S.home, input ? INPUT_PICKER_ID : QUICK_SETTINGS_ID); /* (LG's, if it ends there, is the owner's) */
    if (!strcmp(home_last_foreground(S.home), NATIVE_ID)) {
        emit(input ? "inputs" : "controlCenter");
        later_opened(l, "controlCenter");
    } else if (input && overlay_is_open(S.overlay)) {
        overlay_again_input(S.overlay, on_asked_again, l);
    } else {
        l->body = cJSON_Duplicate(body, 1);
        overlay_open(S.overlay, input ? "inputs" : "", on_overlay_open, l);
    }
}

/* ------------------------------------------------------------------ the wallpaper, and the page a phone opens */

static void on_next_picture(LangProblem *err, void *ctx)
{
    if (err) later_fail(ctx, err);
    else later_json(ctx, 200, wallpaper_now());
    problem_free(err);
}

static void wallpaper(HttpReq *req, const cJSON *body)
{
    if (cJSON_IsTrue(js_get(body, "next"))) {
        immich_next(S.immich, on_next_picture, later(req));
        return;
    }
    if (cJSON_IsTrue(js_get(body, "remove"))) {
        if (immich_forget(S.immich) != 0) { /* (first: with its picture gone, an album brings another) */
            fail(req, problem_raw(CONFIG_NOT_WRITTEN));
            return;
        }
        if (wallpaper_remove(S.wallpaper) != 0) {
            char why[256];
            snprintf(why, sizeof why, "the wallpaper can't be removed: %s", strerror(errno));
            fail(req, problem_raw(why));
            return;
        }
    }
    reply(req, 200, wallpaper_now());
}

static void keys(HttpReq *req, const cJSON *body)
{
    reply(req, 200, keys_status_json(S.keys));
}

static void open_keys(HttpReq *req, const cJSON *body)
{
    LangProblem *why = NULL;
    if (keys_open(S.keys, js_str(body, "for"), &why) == 0) {
        keys(req, body);
        return;
    }
    char *shown = lang_shown(why);
    cJSON *o = cJSON_CreateObject();
    cJSON_AddFalseToObject(o, "open");
    cJSON_AddStringToObject(o, "errorText", shown ? shown : "");
    reply(req, 200, o);
    free(shown);
    problem_free(why);
}

static void close_keys(HttpReq *req, const cJSON *body)
{
    keys_close(S.keys);
    keys(req, body);
}

static void keys_qr(HttpReq *req, const cJSON *body)
{
    uint8_t *png;
    size_t len;
    if (keys_qr_png(S.keys, &png, &len) == 0) reply_png(req, png, len);
    else refuse(req, 404, "the keys page isn't open");
}

/* ------------------------------------------------------------------ accounts */

/* A sign-in's code, its QR code through us */
static cJSON *with_qr(cJSON *status)
{
    cJSON *pending = (cJSON *)js_get(status, "pending");
    if (*js_str(pending, "qr")) shelf_proxy(pending, "qr", NULL);
    return status;
}

static void on_link(cJSON *status, const char *err, void *ctx)
{
    on_json_or_text(with_qr(status), err, ctx);
}

static void on_stremio_link(const cJSON *status, const char *err, void *ctx)
{
    on_link(err ? NULL : cJSON_Duplicate(status, 1), err, ctx);
}

static void on_media_link(Loop *loop, cJSON *status, const char *err, void *ctx)
{
    on_link(status, err, ctx);
}

static void on_media_status(Loop *loop, cJSON *status, const char *err, void *ctx)
{
    on_json_or_text(status, err, ctx);
}

/* A media server that can't be asked (it's stopping) says how it is */
static void asked(int rc, Later *l, cJSON *(*status)(void))
{
    if (rc != 0) later_json(l, 200, status());
}

static cJSON *jellyfin_now(void) { return jellyfin_status(S.jellyfin); }
static cJSON *plex_now(void) { return plex_status(S.plex); }
static cJSON *emby_now(void) { return emby_status(S.emby); }

/* Before a code is asked for: whether its sign-in could be kept. If not, the answer is the account as it is, and why. */
static int can_sign_in(HttpReq *req, cJSON *now) /* takes now */
{
    if (config_writable()) {
        cJSON_Delete(now);
        return 1;
    }
    js_set(now, "pending", cJSON_CreateNull());
    js_set(now, "error", cJSON_CreateString(CONFIG_NOT_WRITTEN));
    reply(req, 200, now);
    return 0;
}

/* Signing in: a code (and a QR code, for Stremio and Plex) approved on another device; Emby's is the keys page's.
 * 0 if there's no such thing. */
static int account(HttpReq *req, const char *who, const char *what, const cJSON *body)
{
    int stremio = !strcmp(who, "stremio"), jellyfin = !strcmp(who, "jellyfin"), plex = !strcmp(who, "plex");
    if (!stremio && !shelf_is_media(who)) return 0;
    if (!strcmp(what, "status")) {
        reply(req, 200, with_qr(stremio ? stremio_status_json(S.stremio) : jellyfin ? jellyfin_now() : plex ? plex_now() : emby_now()));
        return 1;
    }
    int link = !strcmp(what, "link"), out = !strcmp(what, "disconnect"), server = !strcmp(what, "server");
    if (!link && !out && !server) return 0;
    if (!body) {
        refuse(req, 405, "POST only");
        return 1;
    }
    if (link && stremio) {
        if (can_sign_in(req, stremio_status_json(S.stremio))) stremio_start_link(S.stremio, on_stremio_link, later(req));
    } else if (link && (jellyfin || plex)) {
        if (!can_sign_in(req, jellyfin ? jellyfin_now() : plex_now())) return 1;
        Later *l = later(req);
        asked(jellyfin ? jellyfin_start_link(S.jellyfin, on_media_link, l) : plex_start_link(S.plex, on_media_link, l), l, jellyfin ? jellyfin_now : plex_now);
    } else if (out && stremio) {
        stremio_sign_out(S.stremio, on_borrowed_or_text, later(req));
    } else if (out && plex) {
        LangProblem *why = NULL;
        reply_or_fail(req, plex_disconnect(S.plex, &why), &why);
    } else if (out) {
        Later *l = later(req);
        asked(jellyfin ? jellyfin_disconnect(S.jellyfin, on_media_status, l) : emby_disconnect(S.emby, on_media_status, l), l, jellyfin ? jellyfin_now : emby_now);
    } else if (server && jellyfin) {
        LangProblem *why = NULL;
        reply_or_fail(req, jellyfin_set_server(S.jellyfin, js_str(body, "url"), &why), &why);
    } else {
        return 0;
    }
    if (out) shelf_forget();
    return 1;
}

static void trakt_now(HttpReq *req, const cJSON *body)
{
    reply(req, 200, trakt_status_json(S.trakt));
}

static void trakt_link(HttpReq *req, const cJSON *body)
{
    if (can_sign_in(req, trakt_status_json(S.trakt))) trakt_start_device(S.trakt, on_borrowed_or_text, later(req));
}

static void trakt_out(HttpReq *req, const cJSON *body)
{
    LangProblem *why = NULL;
    reply_or_fail(req, trakt_disconnect(S.trakt, &why), &why);
    shelf_forget();
}

static void channels(HttpReq *req,const cJSON *body)
{
    reply(req,200,youtube_channels(S.youtube));
}

static void backup(HttpReq *req,const cJSON *body)
{
    const char *op=js_str(body,"operation");
    if (strcmp(op,"export") && strcmp(op,"restore")) { refuse(req,400,"unknown operation"); return; }
    if (!backup_run(!strcmp(op,"restore"))) { refuse(req,400,"backup failed"); return; }
    reply(req,200,cJSON_CreateObject());
}

static void youtube_now(HttpReq *req, const cJSON *body)
{
    reply(req, 200, youtube_status(S.youtube));
}

static void youtube_link(HttpReq *req, const cJSON *body)
{
    if (can_sign_in(req, youtube_status(S.youtube))) youtube_start_device(S.youtube, on_answer, later(req));
}

static void youtube_out(HttpReq *req, const cJSON *body)
{
    LangProblem *why = NULL;
    reply_or_fail(req, youtube_disconnect(S.youtube, &why), &why);
    shelf_forget();
}

/* ------------------------------------------------------------------ opening things */

static void launch(HttpReq *req, const cJSON *body)
{
    const char *id = js_str(body, "id");
    if (!*id) {
        refuse(req, 400, "id is required");
        return;
    }
    cJSON *input = control_input_launch(id); /* (an input behind an AV receiver: its port, told which device) */
    const cJSON *params = js_get(input, "params");
    open_app(js_str(input, "id"), params ? params : js_get(body, "params"), js_str(body, "toast"), js_str(body, "recommendationId"), on_answer, later(req));
    cJSON_Delete(input);
}

/* OK on a Jellyfin or Stremio card */
static void resume(HttpReq *req, const cJSON *body)
{
    open_resume(body, on_reply, later(req));
}

static void on_origin_code(int paired, const char *error, void *ctx)
{
    cJSON *o = cJSON_CreateObject();
    if (paired) cJSON_AddTrueToObject(o, "paired");
    else cJSON_AddStringToObject(o, "error", error ? error : "expired");
    later_json(ctx, 200, o);
}

/* Pairing with Stremio Origin: it shows a code, typed in Home+. 0 if there's no such thing. */
static int stremio_origin(HttpReq *req, const char *what, const cJSON *body)
{
    static const char *const ALL[] = { "status", "pair", "code", "cancel", "forget" };
    size_t i = 0;
    while (i < sizeof ALL / sizeof *ALL && strcmp(what, ALL[i])) i++;
    if (i == sizeof ALL / sizeof *ALL) return 0;
    if (i && !body) {
        refuse(req, 405, "POST");
        return 1;
    }
    if (!strcmp(what, "pair")) {
        open_pair_origin(on_reply, later(req));
        return 1;
    }
    if (!strcmp(what, "code")) {
        stremio_origin_code(S.origin, js_str(body, "code"), on_origin_code, later(req));
        return 1;
    }
    if (!strcmp(what, "cancel")) stremio_origin_cancel(S.origin);
    if (!strcmp(what, "forget") && stremio_origin_forget(S.origin, "in Settings") != 0) {
        fail(req, problem_raw(CONFIG_NOT_WRITTEN));
        return 1;
    }
    reply(req, 200, stremio_origin_status_json(S.origin));
    return 1;
}

/* ------------------------------------------------------------------ what's kept for the launcher */

static cJSON *texts_of(const cJSON *list)
{
    cJSON *out = cJSON_CreateArray();
    const cJSON *v;
    if (!cJSON_IsArray(list)) return out;
    cJSON_ArrayForEach(v, list) {
        char *text = cJSON_IsString(v) ? strdup(v->valuestring) : cJSON_PrintUnformatted(v);
        cJSON_AddItemToArray(out, cJSON_CreateString(text ? text : ""));
        free(text);
    }
    return out;
}

static cJSON *new_layout(const cJSON *order, const cJSON *hidden)
{
    cJSON *o = cJSON_CreateObject();
    cJSON_AddItemToObject(o, "order", texts_of(order));
    cJSON_AddItemToObject(o, "hidden", texts_of(hidden));
    return o;
}

static void layout(HttpReq *req, const cJSON *body)
{
    cJSON *cfg = config_read();
    LangProblem *why = NULL;
    if (body) {
        js_set(cfg, "layout", new_layout(js_get(body, "order"), js_get(body, "hidden")));
        why = config_save(cfg);
    }
    const cJSON *kept = js_get(cfg, "layout");
    if (why) fail(req, why);
    else reply(req, 200, js_yes(kept) ? cJSON_Duplicate(kept, 1) : new_layout(NULL, NULL));
    cJSON_Delete(cfg);
}

static void language(HttpReq *req, const cJSON *body)
{
    LangProblem *why = body ? language_set(body) : NULL;
    if (why) fail(req, why);
    else reply(req, 200, language_state());
}

static void on_spoken(int err, const LangProblem *why, void *ctx)
{
    if (err) {
        later_fail(ctx, why);
        return;
    }
    cJSON *o = cJSON_CreateObject();
    cJSON_AddTrueToObject(o, "returnValue");
    later_json(ctx, 200, o);
}

static void speak(HttpReq *req, const cJSON *body)
{
    cJSON *cfg = config_read();
    speech_speak(S.speech, js_str(body, "text"), cfg, on_spoken, later(req));
    cJSON_Delete(cfg);
}

static void on_prefs(cJSON *prefs, const LangProblem *why, void *ctx)
{
    if (why) later_fail(ctx, why);
    else later_json(ctx, 200, prefs);
}

/* e.g. {"sounds": false} */
static void prefs(HttpReq *req, const cJSON *body)
{
    if (body) prefs_save(body, on_prefs, later(req));
    else reply(req, 200, prefs_now());
}

/* Only fixed, verified HTTPS endpoints. Never use the TV's location. */
static void weather_done(Loop *loop, HttpClientResp *resp, void *ctx)
{
    cJSON *o = resp->err == HTTP_OK && resp->status == 200 ? cJSON_Parse(resp->body) : NULL;
    if (cJSON_IsObject(o) && !cJSON_IsTrue(js_get(o, "error"))) later_json(ctx, 200, o);
    else {
        cJSON_Delete(o);
        later_json(ctx, 502, refusal("weather unavailable"));
    }
}

static void weather_fetch(HttpReq *req, const char *url)
{
    HttpClientReq get = { .url = url, .block_local = 1, .timeout_ms = 5000,
                          .deadline_ms = 8500, .max_body_bytes = 65536 };
    Later *l = later(req);
    if (!http_fetch_async(S.work, S.loop, &get, weather_done, l))
        later_json(l, 503, refusal("weather busy"));
}

typedef struct { Later *response; char path[4096]; cJSON *in,*out; } SmartJob;
static int smart_busy;
static void smart_work(WorkTask *task,void *ctx)
{
    SmartJob *j=ctx;
    j->out=smart_run(task,j->path,j->in);
}
static void smart_done(Loop *loop,void *ctx,int cancelled)
{
    SmartJob *j=ctx;
    smart_busy=0;
    later_json(j->response,j->out?200:503,j->out?j->out:refusal("busy"));
    cJSON_Delete(j->in);free(j);
}
static void smart_api(HttpReq *req,const cJSON *body)
{
    if(smart_busy || !body) { refuse(req,409,"busy");return; }
    SmartJob *j=calloc(1,sizeof *j);
    if(!j) { refuse(req,503,"busy");return; }
    snprintf(j->path,sizeof j->path,"%s/smart-life.json",config_dir_path());
    j->in=cJSON_Duplicate(body,1);j->response=later(req);smart_busy=1;
    if(!work_submit(S.work,smart_work,smart_done,j)) smart_done(S.loop,j,1);
}

/* One city, two dates. Shared by the launcher and the background notifications. */
#include "luna_bus.h"
#include <time.h>
typedef struct {
    char date[16];
    cJSON *json;
    time_t retry;
    Later *wait;
    int pending;
} PrayDay;
static struct {
    PrayDay day[2];
    unsigned gen;
    int enabled,alerts,local,mask,hasOffset,offset;
    double lat,lon;
    LoopTimerId timer;
    time_t last;
} prayer;
static const char *const keysP[]={"fajr","dhuhr","asr","maghreb","isha"};
static const char *const titleP[]={"Fajr","Dhuhr","Asr","Maghrib","Isha"};
static void pray_clear(PrayDay *d)
{
    if(d->wait) later_json(d->wait,503,refusal("date changed"));
    cJSON_Delete(d->json);*d=(PrayDay){0};
}
static cJSON *pray_parse(cJSON *raw,const char *date)
{
    cJSON *o=cJSON_CreateObject();
    const cJSON *v=js_get(js_get(raw,"data"),"timings");
    if(prayer.local && strcmp(js_str(raw,"date"),date)) goto fail;
    cJSON_AddStringToObject(o,"date",date);
    int last=-1;
    for(int i=0;i<5;i++){
        const char *s=prayer.local?js_str(raw,keysP[i]):js_str(v,titleP[i]);
        if(!prayer.local) {
            if(strncmp(s,date,10)||s[10]!='T') goto fail;
            s+=11;
            int zh,zm;
            if(strlen(s)!=14 || (s[8]!='+' && s[8]!='-') || sscanf(s+9,"%2d:%2d",&zh,&zm)!=2 || zh>14 || zm>59) goto fail;
            cJSON_AddNumberToObject(o,titleP[i],(zh*60+zm)*(s[8]=='-'?-1:1));
        }
        int h,m;
        if(sscanf(s,"%2d:%2d",&h,&m)!=2 || h<0 || h>23 || m<0 || m>59 || h*60+m<=last) goto fail;
        last=h*60+m;
        char line[16];snprintf(line,sizeof line,"%02d:%02d",h,m);
        cJSON_AddStringToObject(o,keysP[i],line);
    }
    return o;
fail:
    cJSON_Delete(o);return NULL;
}
typedef struct { unsigned gen; char date[16]; } PrayerJob;
static void pray_done(Loop *loop,HttpClientResp *resp,void *ctx)
{
    PrayerJob *j=ctx;
    for(int i=0;i<2 && j->gen==prayer.gen;i++) {
        PrayDay *d=prayer.day+i;
        if(strcmp(j->date,d->date)) continue;
        cJSON *raw=resp->err==HTTP_OK && resp->status==200?cJSON_Parse(resp->body):NULL;
        d->pending=0;
        d->json=raw?pray_parse(raw,d->date):NULL;
        if(d->json && !prayer.local && (!i||!prayer.hasOffset)){
            prayer.hasOffset=1;
            prayer.offset=js_get(d->json,"Dhuhr")->valueint;
        }
        cJSON_Delete(raw);
        if(d->wait) later_json(d->wait,d->json?200:502,d->json?cJSON_Duplicate(d->json,1):refusal("prayer unavailable"));
        d->wait=NULL;
    }
    free(j);
}
static void pray_fetch(PrayDay *d)
{
    if(d->json || d->pending || d->retry>time(NULL)) return;
    char url[320];
    if(prayer.local) snprintf(url,sizeof url,"https://www.islamjkpg.se/api/day/%.10s",d->date);
    else snprintf(url,sizeof url,"https://api.aladhan.com/v1/timings/%.2s-%.2s-%.4s?latitude=%.5f&longitude=%.5f&method=3&iso8601=true",d->date+8,d->date+5,d->date,prayer.lat,prayer.lon);
    PrayerJob *j=calloc(1,sizeof *j);
    if(!j) return;
    j->gen=prayer.gen;strcpy(j->date,d->date);
    HttpClientReq get={.url=url,.block_local=1,.timeout_ms=5500,.deadline_ms=8500,.max_body_bytes=65536};
    d->retry=time(NULL)+300;
    if(http_fetch_async(S.work,S.loop,&get,pray_done,j)) d->pending=1;
    else free(j);
}
static void pray_dates(time_t now)
{
    struct tm tm;
    if(prayer.hasOffset) {
        now+=prayer.offset*60;
        if(!gmtime_r(&now,&tm)) return;
    } else if(!localtime_r(&now,&tm)) return;
    for(int i=0;i<2;i++){
        char date[16];strftime(date,sizeof date,"%Y-%m-%d",&tm);
        PrayDay *d=prayer.day+i;
        if(strcmp(date,d->date)){
            pray_clear(d);
            if(!i && !strcmp(date,prayer.day[1].date)){
                *d=prayer.day[1];prayer.day[1]=(PrayDay){0};
            }
            strcpy(d->date,date);
            if(!i && d->json && !prayer.local) prayer.offset=js_get(d->json,"Dhuhr")->valueint;
        }
        pray_fetch(d);
        tm.tm_hour=12;tm.tm_mday++;tm.tm_isdst=-1;mktime(&tm);
    }
}
#include "../../native/src/lunar.h"
#include "luna_util.h"
static void notice_reply(const cJSON *reply,void *ctx)
{
    char *message=ctx;
    if(!cJSON_IsTrue(js_get(reply,"returnValue")) && prayer.enabled && prayer.alerts && !home_on_screen(S.home)){
        cJSON *p=cJSON_CreateObject();
        cJSON_AddStringToObject(p,"sourceId",NATIVE_ID);
        cJSON_AddStringToObject(p,"message",message);
        luna_call_obj("luna://com.webos.notification/createToast",p,0,NULL,NULL);
        cJSON_Delete(p);
    }
    free(message);
}
static void notice_open(const char *msg,time_t now)
{
    char url[1200];snprintf(url,sizeof url,"file://%s/qml/PrayerNotice.qml",S.app_dir);
    cJSON *launch=cJSON_CreateObject(),*prefs=prefs_now();
    const cJSON *cfg=js_get(prefs,"prayer");
    cJSON_AddStringToObject(launch,"appId",NATIVE_ID ".prayer");
    cJSON_AddStringToObject(launch,"main",url);
    cJSON_AddStringToObject(launch,"windowType","_WEBOS_SYSTEM_UI_TYPE_OVERLAY");
    cJSON_AddStringToObject(launch,"defaultWindowType","overlay");
    cJSON *p=cJSON_AddObjectToObject(launch,"params");
    cJSON_AddStringToObject(p,"message",msg);
    const cJSON *corner=js_get(cfg,"corner"),*duration=js_get(cfg,"seconds");
    cJSON_AddNumberToObject(p,"corner",corner?corner->valueint&3:0);
    int sec=duration?duration->valueint:5;
    cJSON_AddNumberToObject(p,"seconds",sec>=3 && sec<=10?sec:5);
    cJSON_AddBoolToObject(p,"still",js_yes(js_get(prefs,"reduceMotion")));
    cJSON_AddBoolToObject(p,"solid",js_yes(js_get(prefs,"reduceTransparency"))||js_yes(js_get(prefs,"highContrast")));
    cJSON_AddBoolToObject(p,"sound",js_yes(js_get(cfg,"sound")));
    cJSON_AddNumberToObject(p,"angle",prayer_angle(now));
    luna_ask(LUNA_SYSUI "/launch",launch,notice_reply,strdup(msg));
    cJSON_Delete(launch);cJSON_Delete(prefs);
}
static void pray_tick(Loop *loop,void *ctx)
{
    time_t now=time(NULL);
    prayer.timer=loop_timer_add(loop,(60-now%60)*1000+120,0,pray_tick,NULL);
    if(now<1735689600 || !home_tv_awake(S.home)) return;
    pray_dates(now);
    if(home_on_screen(S.home)|| !*home_last_foreground(S.home) || prayer.last==now/60 || now%60>8) return;
    static const int lead[]={15,10,5,1,0};
    for(int i=0;i<2;i++){
        PrayDay *d=prayer.day+i;
        if(!d->json) continue;
        for(int k=0;k<5;k++){
            struct tm t={.tm_isdst=-1};
            sscanf(d->date,"%d-%d-%d",&t.tm_year,&t.tm_mon,&t.tm_mday);t.tm_year-=1900;t.tm_mon--;
            sscanf(js_str(d->json,keysP[k]),"%d:%d",&t.tm_hour,&t.tm_min);
            const cJSON *off=js_get(d->json,titleP[k]);
            time_t when=off?timegm(&t)-off->valueint*60:mktime(&t);
            int left=when/60-now/60;
            for(int n=0;n<5;n++) if(left==lead[n] && (prayer.mask&(1<<n))) {
                char msg[100];
                if(left) snprintf(msg,sizeof msg,"%s om %d min",titleP[k],left);
                else snprintf(msg,sizeof msg,"Dags för %s",titleP[k]);
                notice_open(msg,now);prayer.last=now/60;return;
            }
        }
    }
}
void prayer_reload(void)
{
    cJSON *prefs=prefs_now();
    const cJSON *p=js_get(prefs,"prayer"),*mask=js_get(p,"mask");
    double lat=cJSON_GetNumberValue(js_get(p,"latitude")),lon=cJSON_GetNumberValue(js_get(p,"longitude"));
    int enabled=!cJSON_IsFalse(js_get(p,"enabled"));
    if(!isfinite(lat)||!isfinite(lon)||fabs(lat)>90||fabs(lon)>180){lat=57.78;lon=14.16;}
    if(prayer.enabled!=enabled||lat!=prayer.lat||lon!=prayer.lon) {
        prayer.hasOffset=0;prayer.gen++;for(int i=0;i<2;i++) pray_clear(prayer.day+i);
    }
    prayer.enabled=enabled;prayer.lat=lat;prayer.lon=lon;
    prayer.local=fabs(lat-57.78)<.05 && fabs(lon-14.16)<.08 && (!*js_str(p,"name")|| !strcmp(js_str(p,"name"),"Jönköping"));
    prayer.alerts=!cJSON_IsFalse(js_get(p,"overlay"));
    prayer.mask=mask?mask->valueint:31;
    if(prayer.timer) loop_timer_cancel(S.loop,prayer.timer);
    prayer.timer=0;
    if(enabled && prayer.alerts && prayer.mask) prayer.timer=loop_timer_add(S.loop,1200,0,pray_tick,NULL);
    cJSON_Delete(prefs);
}
static void prayer_day(HttpReq *req, const cJSON *body)
{
    if(!prayer.enabled){refuse(req,403,"disabled");return;}
    pray_dates(time(NULL));
    for(int i=0;i<2;i++){
        PrayDay *d=prayer.day+i;
        if(strcmp(js_str(body,"date"),d->date)) continue;
        if(d->json) reply(req,200,cJSON_Duplicate(d->json,1));
        else if(d->pending && !d->wait) d->wait=later(req);
        else refuse(req,503,"unavailable");
        return;
    }
    if(prayer.hasOffset){
        cJSON *hint=cJSON_CreateObject();
        cJSON_AddNumberToObject(hint,"offset",prayer.offset);
        reply(req,200,hint);return;
    }
    refuse(req,400,"invalid date");
}

static void weather_search(HttpReq *req, const cJSON *body)
{
    const char *q = js_str(body, "query");
    if (strlen(q) < 2 || strlen(q) > 96) { refuse(req, 400, "invalid query"); return; }
    char *encoded = url_encode(q), url[512];
    snprintf(url, sizeof url, "https://geocoding-api.open-meteo.com/v1/search?name=%s&count=6&language=%.2s&format=json",
             encoded ? encoded : "", lang_tag());
    free(encoded);
    weather_fetch(req, url);
}

static void weather_now(HttpReq *req, const cJSON *body)
{
    cJSON *p = prefs_now();
    const cJSON *w = js_get(p, "weather"), *lat = js_get(w, "latitude"), *lon = js_get(w, "longitude");
    if (!cJSON_IsTrue(js_get(w, "enabled")) || !cJSON_IsNumber(lat) || !cJSON_IsNumber(lon) ||
        !(fabs(lat->valuedouble) <= 90 && fabs(lon->valuedouble) <= 180)) {
        cJSON_Delete(p);
        refuse(req, 400, "weather disabled or missing city");
        return;
    }
    char url[384];
    snprintf(url, sizeof url, "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
        "&current=temperature_2m,weather_code,is_day&daily=temperature_2m_max,temperature_2m_min,weather_code,precipitation_probability_max&timezone=auto&forecast_days=5",
        lat->valuedouble, lon->valuedouble);
    cJSON_Delete(p);
    weather_fetch(req, url);
}

static void native_log(HttpReq *req, const cJSON *body)
{
    char *line = js_first(js_str(body, "message"), 500);
    log_msg("native: %s", line ? line : "");
    free(line);
    cJSON *o = cJSON_CreateObject();
    cJSON_AddTrueToObject(o, "returnValue");
    reply(req, 200, o);
}

/* ------------------------------------------------------------------ which of them */

typedef struct {
    const char *path;
    int post; /* for a POST alone */
    void (*run)(HttpReq *req, const cJSON *body);
} Route;

static const Route ROUTES[] = {
    { "/api/updates", 0, updates },
    { "/api/apps", 0, apps },
    { "/api/stremio", 0, continue_watching },
    { "/api/continue", 0, continue_watching },
    { "/api/featured", 0, featured },
    { "/api/overlay", 1, overlay },
    { "/api/control", 0, control },
    { "/api/system", 0, system_apps },
    { "/api/running", 0, running },
    { "/api/close", 1, close_apps },
    { "/api/remove", 1, remove_app },
    { "/api/uninstall", 1, uninstall },
    { "/api/home", 0, home },
    { "/api/settings", 1, settings },
    { "/api/events", 0, events },
    { "/api/key", 1, remote_key },
    { "/api/wallpaper", 0, wallpaper },
    { "/api/keys", 0, keys },
    { "/api/keys/open", 1, open_keys },
    { "/api/keys/close", 1, close_keys },
    { "/api/keys/qr", 0, keys_qr },
    { "/api/trakt/status", 0, trakt_now },
    { "/api/trakt/link", 1, trakt_link },
    { "/api/trakt/disconnect", 1, trakt_out },
    { "/api/youtube/channels", 0, channels },
    { "/api/backup", 1, backup },
    { "/api/youtube/status", 0, youtube_now },
    { "/api/youtube/link", 1, youtube_link },
    { "/api/youtube/disconnect", 1, youtube_out },
    { "/api/launch", 1, launch },
    { "/api/resume", 1, resume },
    { "/api/layout", 0, layout },
    { "/api/language", 0, language },
    { "/api/speak", 1, speak },
    { "/api/smart", 1, smart_api },
    { "/api/prayer/day", 1, prayer_day },
    { "/api/weather/search", 1, weather_search },
    { "/api/weather/now", 0, weather_now },
    { "/api/prefs", 0, prefs },
    { "/api/log", 1, native_log },
};

static const char *after(const char *s, const char *start)
{
    size_t n = strlen(start);
    return strncmp(s, start, n) ? NULL : s + n;
}

/* The paths with a name in them: 0 if it's none of them */
static int named_route(HttpReq *req, const char *path, const cJSON *body)
{
    const char *rest;
    if ((rest = after(path, "/api/about/qr/"))) { /* for a phone: Home+'s GitHub page, a compatibility report, a wrong translation (about.c) */
        uint8_t *png;
        size_t len;
        if (about_qr_png(rest, NULL, lang_tag(), &png, &len) != 0) return 0;
        reply_png(req, png, len);
        return 1;
    }
    if ((rest = after(path, "/api/stremio-origin/"))) return stremio_origin(req, rest, body);
    if ((rest = after(path, "/img/"))) {
        images_serve(S.images, req, rest);
        return 1;
    }
    char who[16];
    int end = 0;
    if (sscanf(path, "/api/%15[a-z]/%n", who, &end) != 1 || !end) return 0;
    return account(req, who, path + end, body);
}

static void handle(HttpReq *req)
{
    int post = !strcmp(http_req_method(req), "POST");
    const char *path = http_req_raw_pathname(req);
    cJSON *body = post ? http_req_json(req) : NULL;
    const Route *r = ROUTES, *end = ROUTES + sizeof ROUTES / sizeof *ROUTES;
    while (r < end && (strcmp(r->path, path) || (r->post && !post))) r++;
    if (r < end) r->run(req, body);
    else if (!named_route(req, path, body)) refuse(req, 404, "not found");
    cJSON_Delete(body);
}

/* ------------------------------------------------------------------ before the token */

/* Only whether Home+ is set up: the launcher asks before it has a token */
static void status(HttpReq *req)
{
    int token = token_write(); /* again: installing the launcher replaces its folder */
    language_write();
    cJSON *cfg = config_read(), *o = cJSON_CreateObject();
    cJSON_AddStringToObject(o, "id", S.service_id); /* (the launcher checks it's its own: the old Home+'s, still installed, takes the same port) */
    cJSON_AddStringToObject(o, "version", HOMEPLUS_VERSION);
    cJSON_AddBoolToObject(o, "elevated", is_root());
    cJSON_AddBoolToObject(o, "token", token);
    cJSON_AddBoolToObject(o, "bootScript", home_boot_script_exists(S.home));
    cJSON_AddBoolToObject(o, "homeAsked", js_yes(js_get(cfg, "homeAsked")));
    cJSON_AddStringToObject(o, "homeMode", home_mode(S.home, cfg));
    cJSON_AddBoolToObject(o, "onboarded", home_onboarded(cfg));
    cJSON_AddBoolToObject(o, "tmdbConfigured", js_yes(js_get(cfg, "tmdbKey")));
    cJSON_AddStringToObject(o, "language", lang_tag()); /* (before the launcher asks for anything else: what it shows next is in it) */
    cJSON_Delete(cfg);
    reply(req, 200, o);
}

static void on_restart(Loop *loop, void *ctx)
{
    (void)loop;
    (void)ctx;
    _exit(0);
}

/* The launcher just had Homebrew Channel elevate us: exit, so the next start runs as root */
static void restart(HttpReq *req)
{
    log_msg("restart requested (not elevated yet)");
    cJSON *o = cJSON_CreateObject();
    cJSON_AddTrueToObject(o, "returnValue");
    reply(req, 200, o);
    loop_timer_add(S.loop, 200, 0, on_restart, NULL);
}

/* The wallpaper, by its version: a new picture is a new address, so this one never changes */
static void wallpaper_picture(HttpReq *req, const char *version)
{
    size_t len = 0;
    uint8_t *jpeg = wallpaper_read(S.wallpaper, version, &len);
    if (jpeg) http_reply(req, 200, "image/jpeg", "Cache-Control: no-store\r\n", jpeg, len);
    else http_reply_empty(req, 404);
    free(jpeg);
}

static int allowed(HttpReq *req)
{
    if (!http_req_is_local(req)) return 0;
    if (http_req_token_eq(req, S.token)) return 1;
    return !strcmp(http_req_method(req), "POST") && !strcmp(http_req_raw_path(req), "/api/key") && http_req_token_eq(req, home_key_token(S.home)); /* (the key filter's) */
}

void api_handle(HttpReq *req, void *ctx)
{
    (void)ctx;
    const char *url = http_req_raw_path(req), *rest;
    if (!strcmp(url, "/api/status") && http_req_is_local(req)) {
        status(req);
        return;
    }
    /* (refused once elevated, so it can't be used to knock a working service over) */
    if (!strcmp(url, "/api/restart") && !strcmp(http_req_method(req), "POST") && http_req_is_local(req) && !is_root()) {
        restart(req);
        return;
    }
    if (!allowed(req)) {
        http_reply_empty(req, 403);
        return;
    }
    if (after(url, "/api/") || after(url, "/img/")) {
        handle(req);
        return;
    }
    if ((rest = after(url, "/wallpaper/"))) {
        wallpaper_picture(req, rest);
        return;
    }
    int art = (rest = after(url, "/art/")) != NULL;
    if (!art) rest = after(url, "/icon/");
    size_t n = rest ? strcspn(rest, "/?") : 0;
    if (!n) {
        http_reply_empty(req, 404);
        return;
    }
    char *id = strndup(rest, n);
    if (art) apps_serve_art(S.apps, req, id);
    else apps_serve_icon(S.apps, req, id);
    free(id);
}
