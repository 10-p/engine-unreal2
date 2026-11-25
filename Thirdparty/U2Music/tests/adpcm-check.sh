#!/bin/sh
# Compares U2Music's wave decoder (MS ADPCM and PCM) with ffmpeg's on every wave of the given containers.
# Usage: adpcm-check.sh <u2music-tests binary> <work dir> <container.con>...
# Each embedded RIFF WAVE is cut out as a file, decoded by both to raw 16-bit samples and compared byte for byte.
# Needs python3 and ffmpeg. The work dir is emptied of its .wav/.raw files afterwards.
set -e
TESTS=${1:?usage: adpcm-check.sh <u2music-tests> <work dir> <container.con>...}
WORK=${2:?usage}
shift 2
mkdir -p "$WORK"
command -v ffmpeg >/dev/null || { echo "adpcm-check: ffmpeg not found"; exit 77; }
fail=0; total=0
for con in "$@"; do
	stem=$(basename "$con" .con)
	python3 -I - "$con" "$WORK/$stem" <<'EOF'
import struct, sys
data = open(sys.argv[1], 'rb').read()
n = 0
def walk(off, end):
    global n
    while off + 8 <= end:
        ck, size = data[off:off+4], struct.unpack_from('<I', data, off+4)[0]
        if ck in (b'RIFF', b'LIST'):
            typ = data[off+8:off+12]
            if ck == b'RIFF' and typ == b'WAVE':
                open('%s-%03d.wav' % (sys.argv[2], n), 'wb').write(data[off:off+8+size])
                n += 1
            else:
                walk(off + 12, off + 8 + size)
        off += 8 + size + (size & 1)
walk(0, len(data))
EOF
	for w in "$WORK/$stem"-*.wav; do
		[ -e "$w" ] || continue
		total=$((total+1))
		ffmpeg -v error -y -i "$w" -f s16le -acodec pcm_s16le "$w.ref.raw"
		"$TESTS" decode "$w" "$w.ours.raw" > /dev/null
		if cmp -s "$w.ref.raw" "$w.ours.raw"; then
			:
		else
			echo "DIFFERENT: $w ($(stat -c %s "$w.ref.raw") vs $(stat -c %s "$w.ours.raw") bytes)"
			cmp "$w.ref.raw" "$w.ours.raw" | head -1
			fail=$((fail+1))
		fi
		rm -f "$w" "$w.ref.raw" "$w.ours.raw"
	done
done
echo "adpcm-check: $total waves, $fail different"
[ $fail -eq 0 ]
