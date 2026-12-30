#!/bin/bash
# Starts the game and keeps its output in serious_sam_log.txt beside this file
# (the run before in serious_sam_log.prev.txt). An argument, if any, is the
# folder of the extracted USA disc.
[ -n "$1" ] && set -- "$(readlink -f "$1")"
cd "$(dirname "$(readlink -f "$0")")" || exit 1
[ -f serious_sam_log.txt ] && mv -f serious_sam_log.txt serious_sam_log.prev.txt
./serious_sam_recomp "$@" 2>&1 | tee serious_sam_log.txt
exit "${PIPESTATUS[0]}"
