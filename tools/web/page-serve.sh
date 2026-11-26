#!/bin/bash
# Serves the assembled Unreal II page (tools/web/page-assemble.sh) with the frontend's static server: cross-origin
# isolated (COOP/COEP), files read at each request, so a page assembled again is served at once.
#
#   tools/web/page-serve.sh [port] [--tls]     stays in the foreground; Ctrl-C stops it (default port 24781)
#
# --tls serves HTTPS on every interface with the frontend's development certificate, for a browser on another
# machine (a page gets its threads only on a trusted origin); without it the page is http://localhost:<port>/.
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
W=$(cd "$REPO/.." && pwd)
FE=${U2_FRONTEND:-$W/unreal-frontend-arch-private}
PORT=${1:-24781}; shift || true
cd "$FE"
exec node packages/build/bin/ufront-serve.mjs --root "${U2_BOOT_ROOT:-serve-web-unreal2}" --port "$PORT" "$@"
