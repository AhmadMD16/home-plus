set -eu
export HOMEPLUS_TOKEN_FILE="$WX/test-token" HOMEPLUS_LANGUAGE_FILE="$WX/config-lang" HOMEPLUS_CONFIG_DIR="$WX/config" HOMEPLUS_LOCALES_DIR="$PWD/native/assets/locales" HOMEPLUS_PREVIEW=1 HOMEPLUS_LOG="$WX/service.log" HOMEPLUS_RECENTS_FILE="$WX/hist.json" HOMEPLUS_PREVIEW_LANGUAGE=sv
export SDL_VIDEODRIVER=offscreen SDL_RENDER_DRIVER=opengles2 SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=4
node tools/native-preview/harness.js "$WX/art" "$PWD/service" > "$WX/harness.log" 2>&1 &
svc=$!
trap 'kill "$svc" 2>/dev/null || true' EXIT
sleep 1
call(){ curl -fsS --noproxy '*' -H "X-Homeplus-Token: $(cat "$WX/test-token")" -H 'Content-Type: application/json' "http://127.0.0.1:47823/api/$@"; }
call status|head -c 260; echo
