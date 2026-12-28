set -eu
for v in hp-next hp-tag hp341 hp-tag hp341 hp-next hp341 hp-next hp-tag; do
 HOMEPLUS_SERVICE_BIN="$PWD/../$v/service/build/linux/homeplus-service" bash "$X/run" "$v"
done
for v in hp341 hp-tag hp-next hp-next hp-tag hp341; do
 HP_AB_START_ONLY=1 HOMEPLUS_SERVICE_BIN="$PWD/../$v/service/build/linux/homeplus-service" bash "$X/run" "$v" "$v" "$v"
done
python3 "$X/measure.py" "$X"
