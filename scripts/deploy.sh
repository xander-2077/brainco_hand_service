#!/usr/bin/env bash
# Switch a running, user-owned Unitree service. See docs/deployment.md.
set -euo pipefail
cd "$(dirname "$0")/.."
repo=$(pwd -P)
base=$(dirname "$repo")/releases
entry=$repo/bin/brainco_hand_server
service=brainco_hand.service
lib=libbc_stark_sdk.so
fail() { echo "$*" >&2; exit 1; }
link_release() {
    local temp="$base/.$2.$$"
    ln -s -- "$1" "$temp"
    mv -Tf "$temp" "$base/$2"
}
verify() {
    (cd "$1" && sha256sum -c SHA256SUMS && LD_LIBRARY_PATH="$PWD/lib" bin/brainco_hand_server --version)
}
property() { systemctl show "$service" -p "$1" --value; }
check_pid() {
    [[ $1 =~ ^[1-9][0-9]*$ && $(ps -p "$1" -o uid= | tr -d ' ') == "$UID" ]] || return 1
    [[ $(ps -ww -p "$1" -o args=) == "$2" ]] || return 1
    kill -0 "$1"
}
restart() {
    local old=$1 expected=$2 target=$3 pid
    [[ $(property MainPID) == "$old" ]] && check_pid "$old" "$expected" || return 1
    # The server handles SIGINT by stopping both workers and closing the ports.
    kill -INT "$old" || return 1
    for _ in {1..25}; do
        sleep 1
        pid=$(property MainPID)
        if [[ $pid != "$old" ]] && check_pid "$pid" "$target"; then
            sleep 3
            check_pid "$pid" "$target" && systemctl is-active --quiet "$service" && return 0
        fi
    done
    return 1
}

action=${1:-}
case "$action" in
    --prepare|--hands-clear|--rollback) ;;
    *) fail "Usage: scripts/deploy.sh --prepare | --hands-clear" ;;
esac
if [[ "$action" == --rollback && ${2:-} != --hands-clear ]]; then
    fail "Rollback requires --hands-clear"
fi
mkdir -p "$base"
exec 9>"$base/.deploy.lock"
flock -n 9 || fail "Another deployment is running"
if [[ "$action" == --rollback ]]; then
    next=$(readlink "$base/previous") || fail "No previous release"
    [[ $next =~ ^[a-z0-9-]+$ ]] || fail "Invalid previous release"
else
    rev=$(git rev-parse HEAD)
    next=${rev:0:12}
    src="$repo/build/release-$next"
    [[ -f "$src/REVISION" && $(cat "$src/REVISION") == "$rev" ]] || fail "Run scripts/build.sh first"
    verify "$src"
    if [[ ! -d "$base/$next" ]]; then
        tmp=$(mktemp -d "$base/.incoming.XXXXXXXX")
        cp -a "$src/." "$tmp/"
        mv -T "$tmp" "$base/$next"
    fi
    diff -qr "$src" "$base/$next" || fail "Release conflict"
fi
verify "$base/$next"

if [[ "$action" == --prepare ]]; then
    [[ ! -e "$entry" && ! -L "$entry" && ! -L "$base/current" ]] || fail "Use --hands-clear for an existing service"
    mkdir -p bin
    link_release "$next" current
    install -m 755 scripts/launch.sh "$entry"
    exit 0
fi
[[ $(property Restart) == always && $(property User) == "$(id -un)" ]] || fail "Expected a user-owned Restart=always service"
[[ $(property ExecStart) == *"path=$entry ;"* ]] || fail "Unexpected systemd entry point"
pid=$(property MainPID)
if [[ ! -L "$base/current" ]]; then
    # First adoption: snapshot the actual old executable and SDK before switching.
    check_pid "$pid" "$entry" || fail "Unexpected legacy process"
    cmp -s scripts/launch.sh "$entry" && fail "Existing launcher without current release"
    legacy="legacy-$(sha256sum "$entry" | cut -c1-12)"
    tmp=$(mktemp -d "$base/.legacy.XXXXXXXX")
    mkdir "$tmp/bin" "$tmp/lib"
    cp -p "$entry" "$tmp/bin/"
    cp -p "$repo/lib/$(uname -m)/$lib" "$tmp/lib/"
    systemctl cat "$service" > "$tmp/brainco_hand.service"
    (cd "$tmp" && echo "$legacy" > REVISION && sha256sum REVISION bin/brainco_hand_server "lib/$lib" > SHA256SUMS)
    verify "$tmp"
    mv -T "$tmp" "$base/$legacy"
    link_release "$legacy" current
    install -m 755 scripts/launch.sh "$entry.new.$$"
    mv -T "$entry.new.$$" "$entry"
    old_exe=$entry
else
    old_exe="$(readlink -e "$base/current")/bin/brainco_hand_server"
fi
current=$(readlink "$base/current")
[[ $current =~ ^[a-z0-9-]+$ ]] || fail "Invalid current release"
cmp -s scripts/launch.sh "$entry" || fail "Unexpected service launcher"
# A failed first adoption can leave the original executable running.
if [[ $current == legacy-* ]] && check_pid "$pid" "$entry"; then old_exe=$entry; fi
check_pid "$pid" "$old_exe" || fail "Process differs from current release"
[[ $next != "$current" ]] || { echo "Already running $current"; exit 0; }
verify "$base/$current"
link_release "$current" previous
link_release "$next" current
target="$base/$next/bin/brainco_hand_server"
if ! restart "$pid" "$old_exe" "$target"; then
    link_release "$current" current
    live=$(property MainPID)
    if check_pid "$live" "$target"; then
        restart "$live" "$target" "$base/$current/bin/brainco_hand_server" || true
    fi
    fail "Startup failed. Restored the release link to $current. Check systemctl status."
fi
echo "Active $next, previous $current. Verify both hands with scripts/check_touch.py on the PC."
