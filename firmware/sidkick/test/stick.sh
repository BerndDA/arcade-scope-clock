#!/bin/bash
# Files from a stick to the clock (src/stick/read.c, ../common/snes/sfile.c), the stick an image as the Mac formats it. $1: FatFs
set -e
cd "$(dirname "$0")/.."
d=build/stick; rm -rf $d; mkdir -p "$d/files/Some folder"
cc -std=gnu11 -O2 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc/stick -I../common/snes -I"$1" -Wno-unused-parameter -Wno-implicit-fallthrough \
	test/stick.c src/stick/read.c ../common/snes/sfile.c "$1"/ff.c "$1"/ffsystem.c "$1"/ffunicode.c -o $d/stick
crc=$(python3 tools/stick.py $d/files | sed 's/.*crc32 //')
head -c 70001 $d/files/SCOPE.BIN > "$d/files/Some folder/A long name.spc"
long=$(python3 -c "import sys,zlib; print(f'{zlib.crc32(open(sys.argv[1], \"rb\").read()):08x}')" "$d/files/Some folder/A long name.spc")
hdiutil create -quiet -size 64m -layout MBRSPUD -fs "MS-DOS FAT32" -volname TEST -srcfolder $d/files -format UDRW $d/files.dmg
hdiutil convert -quiet $d/files.dmg -format UDTO -o $d/files.cdr
dd if=/dev/zero of=$d/empty.cdr bs=1m count=8 2> /dev/null
$d/stick $d/files.cdr SCOPE.BIN 0 $crc
$d/stick $d/files.cdr SCOPE.BIN 0 $crc 20000
$d/stick $d/files.cdr "Some folder/A long name.spc" 0 $long
$d/stick $d/files.cdr "Some folder/A long name.spc" 0 $long 3000
$d/stick $d/files.cdr none.spc 4
$d/stick $d/empty.cdr SCOPE.BIN 3
cp $d/files.cdr $d/written.cdr
$d/stick $d/written.cdr write
$d/stick $d/written.cdr fill
$d/stick $d/written.cdr SCOPE.BIN 0 $crc
# the file system as it was? (only looks)
disk=$(hdiutil attach -nomount -readonly -imagekey diskimage-class=CRawDiskImage $d/written.cdr | awk '/FAT/ { print $1 }')
fsck_msdos -n $disk > $d/fsck.log || { cat $d/fsck.log; hdiutil detach -quiet $disk; exit 1; }
hdiutil detach -quiet ${disk%s*}
