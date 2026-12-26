#!/usr/bin/env bash
# Saves the whole flash (factory firmware and pet) of one or more consoles to backups/.
#   tools/backup_flash.sh /dev/cu.usbmodem101 [more ports...]
# Restore with: esptool.py --port <port> write_flash 0x0 <file>
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

if [[ $# -eq 0 ]]; then
  sed -n '2,4p' "$0" | sed 's/^# \{0,1\}//' >&2
  exit 1
fi

mkdir -p "$ROOT/backups"
STAMP="$(date +%Y%m%d-%H%M%S)"

backup() {
  local out="$ROOT/backups/xiaomiao-$STAMP-$(basename "$1").bin"
  esptool "$1" "${BAUD:-460800}" read_flash 0x0 0x400000 "$out"
  echo "saved $out"
}
for_each_port backup "$@"
