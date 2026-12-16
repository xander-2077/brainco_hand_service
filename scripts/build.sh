#!/usr/bin/env bash
# Build a committed snapshot. The running service and releases stay untouched.
set -euo pipefail
cd "$(dirname "$0")/.."
git diff --quiet HEAD -- || { echo "Commit tracked changes first" >&2; exit 1; }
rev=$(git rev-parse HEAD)
mkdir -p build
scratch=$(mktemp -d "$PWD/build/snapshot.XXXXXXXX")
trap 'rm -rf -- "$scratch"' EXIT
mkdir "$scratch/src"
# Some Jetsons start with an unset RTC. Ignore archive mtimes when extracting.
git archive "$rev" | tar -xm -C "$scratch/src"
(cd "$scratch/src" && sha256sum -c lib/SHA256SUMS)
cmake -S "$scratch/src" -B "$scratch/obj" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$scratch/release" -DBUILD_TESTING=ON
cmake --build "$scratch/obj" --target brainco_hand_server touch_fixture hand_fixture control_fixture -j "${JOBS:-2}"
(cd "$scratch/obj" && ctest --output-on-failure)
cmake --install "$scratch/obj"
(
    cd "$scratch/release"
    env -u LD_LIBRARY_PATH bin/brainco_hand_server --version
    echo "$rev" > REVISION
    sha256sum REVISION bin/brainco_hand_server lib/libbc_stark_sdk.so lib/VERSION lib/LICENSE > SHA256SUMS
)
dest="$PWD/build/release-${rev:0:12}"
if [[ -d "$dest" ]]; then
    diff -qr "$scratch/release" "$dest" || { echo "Conflicting build at $dest" >&2; exit 1; }
else
    mv -T "$scratch/release" "$dest"
fi
echo "Ready: $dest"
