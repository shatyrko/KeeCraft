#!/usr/bin/env bash
# test-package.sh: builds the package here as the release is built, on Ubuntu 26.04 with its Qt, but leaves it unpacked.
# What is tried before a release is then what gets installed. Needs Docker. The first time it downloads Ubuntu.
# The result is build-package/app/AppRun.
# test-package.sh tests: runs all tests there instead, as the workflow does. Do this before every release.
# "docker rmi keewarden-package" and "docker volume rm keewarden-tests" remove what is kept in Docker.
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
RUN apt-get update && apt-get install -y --no-install-recommends ca-certificates curl git python3 procps && /tmp/install-packages.sh package && /tmp/install-packages.sh && rm -rf /var/lib/apt/lists/*
EOF
docker build --quiet --tag "$IMAGE" "$context" >/dev/null

mkdir -p "$OUT/ccache"

if [[ "${1:-}" == tests ]]; then
    # The tests write beside their data, so they get a copy of it for each part
    data="$context/data"
    mkdir -p "$data"
    # The build itself is in a volume, as this build is too large for a /tmp in memory
    in_ubuntu() {
        local copy
        copy="$(mktemp -d "$data/XXXXXX")"
        cp -R "$REPO_ROOT/tests/data/." "$copy"
        docker run --rm --init --network none --user "$(id -u):$(id -g)" \
            --volume "$REPO_ROOT:/src:ro" --volume "$copy:/src/tests/data" \
            --volume "$OUT/ccache:/ccache" --volume keewarden-tests:/tests \
            --env LC_ALL=C.UTF-8 --env HOME=/tmp --env CCACHE_DIR=/ccache --env BUILD_DIR=/tests/b --workdir /src "$IMAGE" bash -euc "$1"
    }
    docker run --rm --volume keewarden-tests:/tests "$IMAGE" chown "$(id -u):$(id -g)" /tests
    # shellcheck disable=SC2016
    in_ubuntu './scripts/dev/configure.sh -DCMAKE_BUILD_TYPE=Release -DKPXC_FEATURE_DOCS=OFF >/dev/null
        cmake --build "$BUILD_DIR" -j"$(nproc)" | tail -n 1'
    pids=()
    for part in unit gui "smoke e2e"; do
        in_ubuntu "for mode in $part; do ./scripts/dev/test.sh \$mode; done" >"$OUT/tests-${part%% *}.log" 2>&1 &
        pids+=("$!")
    done
    failed=0
    for pid in "${pids[@]}"; do
        wait "$pid" || failed=1
    done
    grep -hE "^FAIL!|tests passed|^Totals|^PASS smoke|\(Failed\)" "$OUT"/tests-*.log || true
    [[ "$failed" -eq 0 ]] || { echo "ERROR: tests failed, see $OUT/tests-*.log" >&2; exit 1; }
    echo "OK: all tests passed with the Qt of the package."
    exit 0
fi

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
