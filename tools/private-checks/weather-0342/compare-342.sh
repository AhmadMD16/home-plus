set -eu
export HP_AB_WEATHER=1
cp "$X/run-enabled" "$X/run"
for v in hp341 hp342 hp342 hp341 hp342 hp341 hp341 hp342; do
 echo "$v"
 HOMEPLUS_SERVICE_BIN="$PWD/../$v/service/build/linux/homeplus-service" bash "$X/run" "$v"
done
for v in hp342 hp341 hp341 hp342 hp341 hp342 hp342 hp341; do
 HP_AB_START_ONLY=1 HOMEPLUS_SERVICE_BIN="$PWD/../$v/service/build/linux/homeplus-service" bash "$X/run" "$v" "$v" "$v"
done
for repeat in 1 2; do
for v in hp341 hp342 hp342 hp341 hp342 hp341 hp341 hp342; do
 echo "$v"
 HOMEPLUS_SERVICE_BIN="$PWD/../$v/service/build/linux/homeplus-service" bash "$X/run" "$v"
done
done
python3 "$X/measure-342.py" "$X"
