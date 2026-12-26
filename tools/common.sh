# Sourced by the flash scripts: finds PlatformIO and esptool.
#   PIO                 pio binary (default: pio on the PATH)
#   PLATFORMIO_CORE_DIR where PlatformIO keeps its packages (default: ~/.platformio)

PIO="${PIO:-pio}"
CORE_DIR="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

if ! PIO_BIN="$(command -v "$PIO")"; then
  echo "PlatformIO was not found. Install it (python3 -m pip install platformio) or set PIO=/path/to/pio" >&2
  exit 1
fi

# PlatformIO brings its own esptool; the Python next to pio has pyserial.
ESPTOOL_PY="$CORE_DIR/packages/tool-esptoolpy/esptool.py"
PIO_PYTHON="$(dirname "$PIO_BIN")/python3"
[[ -x "$PIO_PYTHON" ]] || PIO_PYTHON=python3
if [[ ! -f "$ESPTOOL_PY" ]]; then
  echo "esptool was not found in $CORE_DIR. Run 'pio run -d firmware' once to download it." >&2
  exit 1
fi

esptool() { # port, baud, arguments...
  local port="$1" baud="$2"
  shift 2
  "$PIO_PYTHON" "$ESPTOOL_PY" --chip esp32 --port "$port" --baud "$baud" "$@"
}

# Runs `job <port>` for all ports at once, prints each log as it ends, fails if any of them failed.
for_each_port() { # job, ports...
  local job="$1" port failed=0 logs
  shift
  logs="$(mktemp -d)"
  local pids=()
  for port in "$@"; do
    "$job" "$port" >"$logs/$(basename "$port").log" 2>&1 &
    pids+=($!)
  done
  local i=0
  for port in "$@"; do
    if wait "${pids[$i]}"; then
      echo "ok      $port"
    else
      failed=1
      echo "FAILED  $port"
    fi
    tail -n 4 "$logs/$(basename "$port").log" | sed 's/^/        /'
    i=$((i + 1))
  done
  echo "logs: $logs"
  return "$failed"
}
