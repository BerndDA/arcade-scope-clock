#!/bin/sh
# make test-paged: the HVSC sample flat and paged; every tune must write the
# same (the lines match but for the page count), then the pages per tune.
#   test/paged.sh <HVSC folder> <jobs>
set -e
B=$(cd "$(dirname "$0")/.." && pwd)/build-host
cd "$1"
find MUSICIANS DEMOS GAMES -name '*.sid' | sort | awk 'NR%40==0' | tr '\n' '\0' > "$B/files.txt"
xargs -0 -n 1 -P "$2" "$B/sid_test" < "$B/files.txt" | LC_ALL=C sort > "$B/flat.txt" || true
xargs -0 -n 1 -P "$2" "$B/sid_test_paged" < "$B/files.txt" | LC_ALL=C sort > "$B/paged.txt" || true
LC_ALL=C sed 's/, pages [0-9]*.*$//' "$B/paged.txt" > "$B/paged-cut.txt"
if cmp -s "$B/flat.txt" "$B/paged-cut.txt"; then
	echo "paged: the same writes as flat for all $(wc -l < "$B/flat.txt" | tr -d ' ') tunes"
else
	echo "paged: DIFFERENT from flat:"
	LC_ALL=C diff "$B/flat.txt" "$B/paged-cut.txt" | head -20
	exit 1
fi
LC_ALL=C grep -o 'pages [0-9]*' "$B/paged.txt" | awk '{ print $2 }' | sort -n | awk '{ p[NR] = $1 }
	END { printf "pages per tune (256 bytes each): median %d, 90 %% %d, 99 %% %d, max %d\n", p[int(NR / 2)], p[int(NR * .9)], p[int(NR * .99)], p[NR] }'
