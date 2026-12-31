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
# Its settings, as it saves them: they stay, in and out, after a cut, too; in a sector with more in it they aren't settings
sector() { { printf '\001settings'; head -c 247 /dev/zero; head -c 3840 /dev/zero | LC_ALL=C tr '\0' '\377'; } | dd of="$1" bs=4096 seek=3 conv=notrunc 2> /dev/null; }
cp "$B" "$T/b"; cp "$N" "$T/n"; chmod 600 "$T/b" "$T/n"; sector "$T/b"; sector "$T/n"
cp "$T/b" "$FAKE"; go install && cmp "$FAKE" "$T/n" || no "its settings, in"
go remove && cmp "$FAKE" "$T/b" || no "its settings, out"
for c in 1 2 3; do cp "$T/b" "$FAKE"; CUT=$c go install && no "its settings, cut at $c, and it says nothing"; go install && cmp "$FAKE" "$T/n" || no "its settings, after a cut at $c"; done
cp "$T/b" "$FAKE"; printf x | dd of="$FAKE" bs=1 seek=$((0x3F00)) conv=notrunc 2> /dev/null; go install && no "no settings, and it writes"
cp "$T/b" "$FAKE"; printf x | dd of="$FAKE" bs=1 seek=$((0x19005)) conv=notrunc 2> /dev/null; go install && no "settings and other code, and it writes"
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
# The other version as this loader has it: its first sector changed in both places
both() { old; PYTHONPATH=$(dirname "$0")/../tools python3 -c "import sys, image; b = open(sys.argv[1], 'rb').read(); f = open(sys.argv[2], 'r+b'); f.write(image.start_sector(b)); f.seek(0x1F0000); f.write(open(sys.argv[3], 'rb').read()[0x1F0000:0x1F1000]); f.close()" "$O" "$FAKE" "$N"; }
both; go install && cmp "$FAKE" "$N" || no "another version with this loader"
# An update over the bus, cut off: no note of the SID, and its code half one, half the other, a page missing
half() { both; dd if="$N" of="$FAKE" bs=4096 skip=$((0x19)) seek=$((0x19)) count=6 conv=notrunc 2> /dev/null
  head -c 4096 /dev/zero | LC_ALL=C tr '\0' '\377' > "$T/blank"
  dd if="$T/blank" of="$FAKE" bs=4096 seek=$((0x1F)) conv=notrunc 2> /dev/null; dd if="$T/blank" of="$FAKE" bs=4096 seek=$((0x1F1)) conv=notrunc 2> /dev/null; }
half; go install && cmp "$FAKE" "$N" || no "after an update over the bus that was cut off"
half; go remove && cmp "$FAKE" "$B" || no "after an update over the bus that was cut off, out"
half; dd if="$T/blank" of="$FAKE" bs=4096 seek=0 conv=notrunc 2> /dev/null; go install && cmp "$FAKE" "$N" || no "the same, in the first sector"
# The same half one, but the note says it is whole: that is none we know
half; dd if="$N" of="$FAKE" bs=4096 skip=$((0x1F1)) seek=$((0x1F1)) count=1 conv=notrunc 2> /dev/null; cp "$FAKE" "$T/was"
go install && no "an unknown firmware, and it writes"; cmp "$FAKE" "$T/was" || no "an unknown firmware: written"
head -c 2097152 /dev/zero | LC_ALL=C tr '\0' '\377' > "$FAKE"; go install && no "an empty chip, and it writes"
rm -r "$T"; echo "flash.py: in, again, out, cut off, another version, after an update over the bus cut off, refused: right"
