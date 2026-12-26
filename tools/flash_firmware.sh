#!/usr/bin/env bash
# Builds the firmware and writes it to one or more consoles. The pets stay as they are.
#   tools/flash_firmware.sh /dev/cu.usbmodem101 [more ports...] --force
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

PORTS=()
FORCE=0
for arg in "$@"; do
  if [[ "$arg" == "--force" ]]; then FORCE=1; else PORTS+=("$arg"); fi
done
if [[ "$FORCE" -eq 0 || ${#PORTS[@]} -eq 0 ]]; then
  sed -n '2,3p' "$0" | sed 's/^# \{0,1\}//' >&2
  echo "Refusing to flash without --force. Make a backup first: tools/backup_flash.sh <port>" >&2
  exit 1
fi

"$PIO" run -d "$ROOT/firmware"
BUILD="$ROOT/firmware/.pio/build/xiaomiao"

# Not `pio run -t upload`: that also writes boot_app0.bin to 0xE000. There is no OTA partition here, so
# 0xE000 is the last page of the NVS partition, and every upload could wipe out the page with the pet.
flash() {
  esptool "$1" "${BAUD:-460800}" write_flash -z --flash_mode dio --flash_freq 40m --flash_size 4MB \
    0x1000 "$BUILD/bootloader.bin" 0x8000 "$BUILD/partitions.bin" 0x10000 "$BUILD/firmware.bin"
}
for_each_port flash "${PORTS[@]}"
