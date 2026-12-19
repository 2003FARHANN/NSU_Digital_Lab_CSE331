# Dashboard (Flask + SQLite)

The laptop side of NSU LabMate. It reads the JSON lines the locker sends through the FT232 adapter,
answers every card tap (allow or deny), keeps the cards and loans in SQLite, and shows everything live in
the browser. It works offline: no internet, no CDN, fonts are included.

বাংলা নির্দেশনা: [README.bn.md](README.bn.md)

## Install (once)

Python 3.10 or newer.

```
cd dashboard
python -m pip install -r requirements.txt
```

## Run

| How | Command |
|---|---|
| Real locker (Windows) | double-click `run_dashboard.bat`, type the COM port, Enter |
| Real locker (any OS) | `python app.py --port COM13` (Linux/macOS: `--port /dev/ttyUSB0`) |
| No hardware (demo) | double-click `run_demo.bat`, or `python app.py --demo` |
| Admin PIN for cards and settings | `python app.py --port COM13 --pin 4321` |
| Open from a phone on the same Wi-Fi | `python app.py --port COM13 --pin 4321 --host 0.0.0.0` |

Then open **http://127.0.0.1:5000**. Stop with **Ctrl+C**.
Close any serial terminal (miniterm, Arduino IDE) first: only one program can hold the COM port.

## First use

1. Tap your card on the locker. The OLED and the dashboard show its ID (for example `AA45CC06`).
2. In **Operators**, enter the UID and an English name (the OLED shows English letters only), press
   **Register card**.
3. Tap again and take the kit within 15 s: the loan is recorded. To return, tap and put the kit back
   within 15 s.

## Rules

| Situation when a card is tapped | Reply | Locker |
|---|---|---|
| Card not registered | `DENY UNKNOWN` | shows the card ID, 2 beeps |
| Registered, no open loan, kit in the slot | `ALLOW_PICKUP` | opens, 1 beep |
| Same student who borrowed it, slot empty | `ALLOW_RETURN` | opens, 1 beep |
| The kit is with another student | `DENY BORROWED` | `DENIED`, 2 beeps |
| Records and slot disagree | `DENY CHECK_SLOT` | `DENIED`, 2 beeps |
| Dashboard not running | (no reply in 1.5 s) | `NO SERVER`, 3 beeps |

A loan or return is written only if the IR sensor sees the kit leave or come back within
`PICKUP_WINDOW` (15 s). Otherwise the log says `NO_PICKUP` / `NO_RETURN` and nothing changes.

## Files

| File | What it is |
|---|---|
| `app.py` | Flask server, the single serial reader thread, rules, SQLite, CSV export, demo mode |
| `templates/index.html`, `static/style.css`, `static/app.js` | the dashboard page (polls `/api/state` every second) |
| `static/fonts/` | Chakra Petch and Share Tech Mono (SIL OFL) |
| `labmate.db` | real records, created on first run next to `app.py` (ignored by git) |
| `labmate_demo.db` | demo records, kept apart from the real ones (ignored by git) |

Settings at the top of `app.py`: `PICKUP_WINDOW = 15`, `OFFLINE_AFTER = 6`, `KIT_NAME = "KIT-01"`,
`DEFAULT_HUMIDITY_LIMIT = 70`, `DEFAULT_LOAN_HOURS = 2`. The humidity limit and the overdue time can also
be changed on the page.

## API

| Method | Path | Purpose |
|---|---|---|
| GET | `/api/state` | everything the page shows (status, history, log, loans, operators) |
| POST | `/api/students` | register a card `{uid, name, student_id}` |
| DELETE | `/api/students/<uid>` | remove a card |
| POST | `/api/settings` | `{humidity_limit, loan_hours}` |
| GET | `/loans.csv` | loan register as CSV |
| POST | `/api/demo/<action>` | demo mode only: simulate taps, kit, door, water |

With `--pin`, the POST/DELETE calls need the header `X-Admin-Pin`.

## Troubleshooting

| You see | Fix |
|---|---|
| `Locker offline` with "Access is denied" | another program has the COM port open; close it |
| "could not open port" | adapter unplugged or wrong COM number (Device Manager → Ports) |
| "pyserial is not installed" / `No module named flask` | `python -m pip install -r requirements.txt` |
| OLED shows `NO SERVER` | the dashboard is not running, or runs with `--demo` |
