set -eu
test ! -e versus/series || { echo "Use a fresh benchmark directory." >&2; exit 1; }
mkdir -p logs
bash versus/fast original dim35
RUNSET=warm bash versus/finalrun dim35 original dim35
seq=()
for i in {1..4}; do seq+=(original dim35 dim35 original dim35 original original dim35); done
for i in {1..8}; do seq+=(original:start dim35:start dim35:start original:start dim35:start original:start original:start dim35:start);done
RUNSET=series bash versus/finalrun dim35 "${seq[@]}"
python3 versus/sum.py versus/series original dim35
