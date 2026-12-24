#!/bin/bash
# tools/flash.py against a file: in, again, out; cut off at each write, the original's start stays or the loader is whole
set -u
B=$1 N=$2 O=$3 T=$(mktemp -d); export FAKE=$T/chip PICOTOOL=$(dirname "$0")/picotool
go() { rm -f "$T/chip.n"; python3 "$(dirname "$0")/../tools/flash.py" "$1" "$B" "$N" X "$O" > "$T/out" 2>&1; }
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
# The other version on the chip, as an install of it left it: B's takes its place, cut off at each write, too
old() { rm -f "$FAKE"; cp "$O" "$FAKE"; chmod 600 "$FAKE"; dd if="$N" of="$FAKE" bs=4096 skip=256 seek=256 conv=notrunc 2> /dev/null
  dd if="$N" of="$FAKE" bs=1 skip=4 seek=4 count=4 conv=notrunc 2> /dev/null; printf 'old' | dd of="$FAKE" bs=1 seek=$((0x1F0008)) conv=notrunc 2> /dev/null; }
blank() { [ "$(head -c 4096 "$1" | LC_ALL=C tr -d '\377' | wc -c)" -eq 0 ]; }
old; go install && cmp "$FAKE" "$N" || no "another version"
n=$(cat "$T/chip.n"); [ "$n" -ge 4 ] || no "another version in $n writes"
old; go remove && cmp "$FAKE" "$B" || no "another version, ours out"
cp "$O" "$FAKE"; go install && cmp "$FAKE" "$N" || no "another version alone"
for c in $(seq "$n"); do
  old; cp "$FAKE" "$T/was"; CUT=$c go install && no "another version, cut at $c, and it says nothing"
  if [ "$c" = 1 ]; then cmp "$FAKE" "$T/was" || no "cut at 1"; else blank "$FAKE" || no "another version, cut at $c: something starts"; fi
  go install && cmp "$FAKE" "$N" || no "another version, after a cut at $c"
done
old; printf x | dd of="$FAKE" bs=1 seek=$((0x3005)) conv=notrunc 2> /dev/null; cp "$FAKE" "$T/was"
go install && no "another version with changed settings, and it writes"; cmp "$FAKE" "$T/was" || no "another version, changed settings: written"
head -c 2097152 /dev/zero | LC_ALL=C tr '\0' '\377' > "$FAKE"; go install && no "an empty chip, and it writes"
rm -r "$T"; echo "flash.py: in, again, out, cut off, another version, refused: right"
