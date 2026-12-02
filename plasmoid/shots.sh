#!/bin/sh
# Saves a PNG of the panel in each of its main states into OUT (default: build/shots/), from example
# files dated from today, so the pictures don't age. Needs a build in build/dev.
#   plasmoid/shots.sh [OUT]
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath -m "${1:-$root/build/shots}")
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
day() { date -d "$1" +%F; }
today=$(day today)
cat > "$dir/todo.txt" <<TODO
(A) Reply to Prof. Li about the ablation results @mail due:$(day '+3 days')
Buy milk @shop today:$today.1
Call the bank about the mortgage paperwork and the new account details, which needs the old statements @phone due:$(day '-2 days')
Draft the CVPR rebuttal +AidWalk id:1 today:$today.2
Collect reviewer comments p:1
x $(day yesterday) Re-run baseline on the new split p:1
Write the response letter p:1
Run ablation without depth +AidWalk
x $(day '-20 days') Set up the cluster account +AidWalk
Read chapter 3 of the thesis draft +Thesis
Send figure 2 to Mia +Thesis @waiting
Learn Rust +Someday @someday
Plan trip +Holiday t:$(day '+10 days')
TODO
printf '%s CVPR camera ready +AidWalk\n%s TOEFL\n' "$(day '+12 days')" "$(day '+25 days')" > "$dir/ddl.txt"
mkdir -p "$dir/shots"
QT_QPA_PLATFORM=offscreen QML_IMPORT_PATH="$root/build/dev/qml" \
    /usr/lib64/qt6/bin/qml "$root/plasmoid/shots.qml" -- "$dir"
mkdir -p "$out"
cp "$dir"/shots/*.png "$out"/
echo "$out"
