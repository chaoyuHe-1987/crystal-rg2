#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
case_id=${1:-replay}
case "$case_id" in
  --list) cat "$root/examples/INDEX.txt"; exit 0 ;;
  ''|*[!a-z0-9-]*) echo "案例名称无效。" >&2; exit 2 ;;
esac
input="$root/examples/$case_id"
if [ ! -f "$input/para.ini" ]; then
  echo "案例名称无效。 $case_id" >&2
  cat "$root/examples/INDEX.txt" >&2
  exit 2
fi
mkdir -p "$root/runs"
work=$(mktemp -d "$root/runs/$case_id-XXXXXX")
cp -R "$input/." "$work/"
cd "$work"
echo "运行目录 $work"
"$root/rg2" -p para.ini --plan
exec "$root/rg2" -p para.ini --report run.json
