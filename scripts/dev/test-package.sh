#!/usr/bin/env bash
# test-package.sh: builds the package here as the release is built, on Ubuntu 26.04 with its Qt, but leaves it unpacked.
# What is tried before a release is then what gets installed. Needs Docker. The first time it downloads Ubuntu.
# The result is build-package/app/AppRun. "docker rmi keewarden-package" removes what was downloaded.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="$REPO_ROOT/build-package"
IMAGE=keewarden-package

context="$(mktemp -d)"
trap 'rm -rf "$context"' EXIT
cp "$REPO_ROOT/scripts/dev/install-packages.sh" "$context/"
cat >"$context/Dockerfile" <<'EOF'
FROM ubuntu:26.04
COPY install-packages.sh /tmp/
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl git python3 procps && /tmp/install-packages.sh package && rm -rf /var/lib/apt/lists/*
EOF
docker build --quiet --tag "$IMAGE" "$context" >/dev/null

mkdir -p "$OUT/ccache"
rm -rf "$OUT/app"
version="$(git -C "$REPO_ROOT" describe --tags --abbrev=0 2>/dev/null || echo 0.0.0)-test"
# Without a network, and as the user, so that the files belong to them
docker run --rm --network none --user "$(id -u):$(id -g)" \
    --volume "$REPO_ROOT:/src:ro" --volume "$OUT:/out" \
    --env HOME=/tmp --env CCACHE_DIR=/out/ccache --env VERSION="$version" \
    --env COMMIT="$(git -C "$REPO_ROOT" rev-parse HEAD)" "$IMAGE" bash -euc '
        cmake -S /src -B /out/build -G Ninja \
            -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
            -DCMAKE_BUILD_TYPE=Release \
            -DKPXC_FEATURE_DOCS=OFF \
            -DWITH_TESTS=OFF \
            -DWITH_GUI_TESTS=OFF \
            -DKEEPASSXC_DIST_TYPE=AppImage \
            -DOVERRIDE_VERSION="$VERSION" \
            -DGIT_HEAD_OVERRIDE="$COMMIT"
        cmake --build /out/build -j"$(nproc)"
        /src/scripts/dev/build-appimage.sh --build-dir /out/build --unpacked /out/app'
echo "Start it with: $OUT/app/AppRun"
