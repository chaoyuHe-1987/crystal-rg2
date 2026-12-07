#!/bin/sh
set -eu
cd "$(dirname "$0")"
n=1
while [ -e "graphene-run-$n" ]; do n=$((n + 1)); done
exec ./rg2 -c "load examples/graphyne/graphene.vasp; fscell -unique -2d 3 -cmin 2 -cmax 30 -o graphene-run-$n"
