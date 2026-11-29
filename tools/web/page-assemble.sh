#!/bin/bash
# Assembles the Unreal II page from the engine's web artifacts (build-wasm-perf, and build-wasm as the debug engine the
# page loads with ?debug=1) and the frontend working copy beside this repository (target data in targets/unreal2),
# with the frontend's own tools and no yarn. The game's files are staged in <work>/web-assets/unreal2 as links to the
# retail game folder (<work>/retail, read-only): every copy onto the stage replaces a link, never writes through it.
#   tools/web/page-assemble.sh            the file and dependency manifests, the glue bundles, the Vite app, then the
#                                         served root <frontend>/serve-web-unreal2
#   tools/web/page-assemble.sh stage      stage the game's files again first
#   tools/web/page-assemble.sh assemble   only the served root again (a new engine artifact, nothing else changed)
#   tools/web/page-assemble.sh auto       what a build needs: stage again, then the manifests when a file changed, else
#                                         only the served root (run it after the web builds)
# U2_RETAIL_GAME, U2_STAGE, U2_FRONTEND, U2_BOOT_ROOT, U2_ARTIFACT and U2_DEBUG_ARTIFACT name other folders.
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
W=$(cd "$REPO/.." && pwd)
GAME=$(readlink -f "${U2_RETAIL_GAME:-$W/retail}")
STAGE=${U2_STAGE:-$W/web-assets/unreal2}
FE=${U2_FRONTEND:-$W/unreal-frontend-arch-private}
OUT=${U2_BOOT_ROOT:-$FE/serve-web-unreal2}
ARTIFACT=${U2_ARTIFACT:-$REPO/build-wasm-perf/Source/SDLLaunch}
DEBUG_ARTIFACT=${U2_DEBUG_ARTIFACT:-$REPO/build-wasm/Source/SDLLaunch}
MODE=${1:-}

stage() {
  rm -rf "$STAGE"; mkdir -p "$STAGE"
  # Links to every file of the game; the target's manifestExclude leaves out what the page does not serve.
  cp -rs "$GAME"/. "$STAGE"/
}
listing() { [ -d "$STAGE" ] && ( cd "$STAGE" && find -L . -type f -printf '%P %s %T@\n' | sort | sha256sum ); }
if [ "$MODE" = auto ]; then
  BEFORE=$(listing || true)
  stage
  if [ "$BEFORE" = "$(listing)" ]; then MODE=assemble; else MODE=manifest; fi
  echo "page-assemble: $MODE"
elif [ "$MODE" = stage ] || [ ! -d "$STAGE" ]; then
  stage
fi
[ -d "$DEBUG_ARTIFACT" ] && [ -f "$DEBUG_ARTIFACT/meta.json" ] && DEBUG_ARGS=(--debug-engine-artifact "$DEBUG_ARTIFACT") || DEBUG_ARGS=()

cd "$FE"
if [ "$MODE" != assemble ]; then
  node packages/glue/bin/generate-manifest.cjs "$STAGE" targets/unreal2/file-manifest.json --exclude-from targets/unreal2/target.json
  node packages/glue/bin/generate-deps.cjs "$STAGE" targets/unreal2/file-manifest.json targets/unreal2/dependency-manifest.json \
    --rules-from targets/unreal2/target.json --quiet
  ( cd packages/glue
    E=../../node_modules/esbuild/bin/esbuild
    node $E src/index.js --bundle --format=iife --global-name=ufrontGlue --outfile=dist/ufront-glue.js
    node $E src/cache-worker-entry.js --bundle --format=iife --outfile=dist/ufront-cache-worker.js
    node $E src/telemetry/inline-entry.js --bundle --format=iife --minify --outfile=dist/ufront-telemetry-inline.js
    node $E src/offline/service-worker.js --bundle --format=iife --outfile=dist/ufront-service-worker.js
    node $E src/portal-inline-entry.js --bundle --format=iife --minify --outfile=dist/ufront-portal-inline.js )
  ( cd packages/frontend && UFRONT_TARGET=unreal2 node ../../node_modules/vite/bin/vite.js build && printf unreal2 > .ufront-dist-target )
fi
node packages/build/bin/ufront-build.mjs --target unreal2 --assets "$STAGE" --engine-artifact "$ARTIFACT" "${DEBUG_ARGS[@]}" --skip-build --out "$OUT"
