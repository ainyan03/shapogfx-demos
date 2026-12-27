#!/bin/bash
# Serial log for M5Stack CoreP4X: frame rate and timings every 5 seconds.
set -eux
IDF_PATH="${IDF_PATH:-${HOME}/esp/esp-idf}"
cd "$(dirname "$0")"
source "${IDF_PATH}/export.sh"
if [ $# -ge 1 ]; then idf.py -p "$1" monitor; else idf.py monitor; fi
