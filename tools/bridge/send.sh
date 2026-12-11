#!/bin/sh
# Fuer Claude: Tasten an die Bridge geben.  Nutzung:  sh send.sh '2{ENTER}'
d="$(cd "$(dirname "$0")" && pwd)/inbox"
mkdir -p "$d"
n="$(date +%s%N 2>/dev/null || date +%s)-$$"
printf '%s' "$1" > "$d/.$n.tmp" && mv "$d/.$n.tmp" "$d/$n.cmd"
echo "eingereiht: $1"
