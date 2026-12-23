#!/bin/bash
# tools/flash.py against a file: in, again, out; cut off at each write, the original's start stays or the loader is whole
set -u
B=$1 N=$2 T=$(mktemp -d); export FAKE=$T/chip PICOTOOL=$(dirname "$0")/picotool
go() { rm -f "$T/chip.n"; python3 "$(dirname "$0")/../tools/flash.py" "$1" "$B" "$N" X > "$T/out" 2>&1; }
no() { echo "flash.py: $1"; cat "$T/out"; exit 1; }
cp "$B" "$FAKE"; chmod 600 "$FAKE"
go install && cmp "$FAKE" "$N" || no "install"
go install && cmp "$FAKE" "$N" || no "install again"
go remove && cmp "$FAKE" "$B" || no "remove"
for c in 1 2 3; do
  cp "$B" "$FAKE"; CUT=$c go install && no "cut at $c, and it says nothing"
  cmp -s -n 4096 "$FAKE" "$B" || no "cut at $c: the original doesn't start"
  go install && cmp "$FAKE" "$N" || no "after a cut at $c"
done
cp "$B" "$FAKE"; printf x | dd of="$FAKE" bs=1 seek=300000 conv=notrunc 2> /dev/null; cp "$FAKE" "$T/was"
go install && no "changed settings, and it writes"; cmp "$FAKE" "$T/was" || no "changed settings: written"
cp "$B" "$FAKE"; printf x | dd of="$FAKE" bs=1 seek=100 conv=notrunc 2> /dev/null
go install && no "another firmware, and it writes"
rm -r "$T"; echo "flash.py: in, again, out, cut off, refused: right"
