#!/usr/bin/env sh
# NSU LabMate dashboard - macOS / Linux launcher
#   ./run.sh /dev/ttyUSB0     real locker
#   ./run.sh --demo           no hardware
cd "$(dirname "$0")"
python3 -m pip install -q -r requirements.txt
if [ "$1" = "--demo" ]; then
  exec python3 app.py --demo
else
  exec python3 app.py --port "${1:-/dev/ttyUSB0}"
fi
