#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
case_id=${1:-replay}
case "$case_id" in
  --list) cat "$root/examples/INDEX.txt"; exit 0 ;;
  ''|*[!a-z0-9-]*) echo "Unknown example." >&2; exit 2 ;;
esac
input="$root/examples/$case_id"
if [ ! -f "$input/para.ini" ]; then
  echo "Unknown example. $case_id" >&2
  cat "$root/examples/INDEX.txt" >&2
  exit 2
fi
mkdir -p "$root/runs"
work=$(mktemp -d "$root/runs/$case_id-XXXXXX")
cp -R "$input/." "$work/"
cd "$work"
echo "Run directory $work"
"$root/rg2" -p para.ini --plan
exec "$root/rg2" -p para.ini --report run.json
