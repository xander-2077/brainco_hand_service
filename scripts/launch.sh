#!/usr/bin/env bash
# Stable entry point for the stock systemd unit. Pin executable and SDK together.
set -eu
release=$(readlink -e "$(dirname "$0")/../../releases/current")
export LD_LIBRARY_PATH="$release/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$release/bin/brainco_hand_server" "$@"
