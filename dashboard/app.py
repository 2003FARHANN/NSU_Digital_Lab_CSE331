"""
NSU LabMate - Smart Lab Kit Locker dashboard
Flask + SQLite + pyserial

Reads one JSON line at a time from the STM32 (through the USB-serial adapter):
  {"event":"STATUS","present":true,"door":"CLOSED","temp_c":23.4,"humidity_pct":55,
   "water":4046,"leak":false,"locked":true}
  {"event":"CARD_SCANNED","uid":"AA45CC06","kit":"KIT-01","present":true}

The dashboard answers every card tap on the same serial line (step 7C):
  {"cmd":"ALLOW_PICKUP","session":"L42","name":"Sayed"}   -> STM32 opens the bolt
  {"cmd":"ALLOW_RETURN","session":"L43","name":"Sayed"}   -> STM32 opens the bolt
  {"cmd":"DENY","reason":"UNKNOWN"|"BORROWED"|"CHECK_SLOT"} -> bolt stays closed

A loan or a return is recorded only when the IR sensor confirms it:
  card scanned + kit was in the slot  -> slot becomes empty within PICKUP_WINDOW -> loan
  borrower scans  + slot was empty    -> kit put back within PICKUP_WINDOW       -> return

Run:
  python app.py --port COM13      (real locker)
  python app.py --demo            (no hardware, separate demo database)
"""

import argparse
import csv
import io
import json
import os
import random
import sqlite3
import threading
import time
from collections import deque
from datetime import datetime

from flask import Flask, Response, jsonify, render_template, request

# ---------------------------------------------------------------- settings
BAUD = 115200
PICKUP_WINDOW = 15        # seconds to take or return the kit after a card tap
OFFLINE_AFTER = 6         # seconds without a message = locker offline
KIT_NAME = "KIT-01"
DEFAULT_HUMIDITY_LIMIT = 70
DEFAULT_LOAN_HOURS = 2      # a loan open longer than this is shown as overdue
HISTORY_SECONDS = 600       # temperature/humidity graph covers the last 10 minutes

app = Flask(__name__)
db_lock = threading.Lock()
state_lock = threading.Lock()
BASE_DIR = os.path.dirname(os.path.abspath(__file__))   # database lives next to app.py
DB_PATH = os.path.join(BASE_DIR, "labmate.db")
DEMO = False
ADMIN_PIN = ""              # set with --pin: needed to add/remove cards and change settings
session_counter = 0
history = deque()           # (epoch seconds, temp_c, humidity_pct)

state = {
    "port": None,
    "last_msg_time": 0.0,
    "present": None,
    "door": None,
    "door_cm": None,
    "temp_c": None,
    "humidity_pct": None,
    "water": None,
    "leak": None,
    "locked": None,
    "last_event": "Nothing has happened yet",
    "last_event_time": None,
    "last_unknown_uid": None,
    "pending": None,        # {"type": "pickup"/"return", "uid", "name", "expires"}
    "serial_error": None,
    "last_reply": None,
}


def now_str():
    return datetime.now().strftime("%Y-%m-%d %H:%M:%S")


# ---------------------------------------------------------------- database
def db_connect():
    conn = sqlite3.connect(DB_PATH)
    conn.row_factory = sqlite3.Row
    return conn


def db_init():
    with db_lock, db_connect() as conn:
        conn.executescript(
            """
            CREATE TABLE IF NOT EXISTS students (
                uid TEXT PRIMARY KEY,
                name TEXT NOT NULL,
                student_id TEXT,
                created_at TEXT
            );
            CREATE TABLE IF NOT EXISTS loans (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                uid TEXT, name TEXT, kit TEXT,
                taken_at TEXT, returned_at TEXT
            );
            CREATE TABLE IF NOT EXISTS events (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                ts TEXT, kind TEXT, detail TEXT
            );
            CREATE TABLE IF NOT EXISTS settings (
                key TEXT PRIMARY KEY, value TEXT
            );
            """
        )
        conn.execute(
            "INSERT OR IGNORE INTO settings(key, value) VALUES('humidity_limit', ?)",
            (str(DEFAULT_HUMIDITY_LIMIT),),
        )
        conn.execute(
            "INSERT OR IGNORE INTO settings(key, value) VALUES('loan_hours', ?)",
            (str(DEFAULT_LOAN_HOURS),),
        )


def db_query(sql, args=(), one=False):
    with db_lock, db_connect() as conn:
        rows = conn.execute(sql, args).fetchall()
    rows = [dict(r) for r in rows]
    return (rows[0] if rows else None) if one else rows


def db_exec(sql, args=()):
    with db_lock, db_connect() as conn:
        conn.execute(sql, args)


def log_event(kind, detail):
    db_exec("INSERT INTO events(ts, kind, detail) VALUES(?,?,?)", (now_str(), kind, detail))
    with state_lock:
        state["last_event"] = detail
        state["last_event_time"] = now_str()


def get_setting(key, default):
    row = db_query("SELECT value FROM settings WHERE key=?", (key,), one=True)
    return row["value"] if row else default


def pin_ok():
    """True when no PIN is set, or the request carries the right one."""
    return not ADMIN_PIN or request.headers.get("X-Admin-Pin", "") == ADMIN_PIN


def pin_refused():
    return jsonify({"ok": False, "error": "Admin PIN needed. Type it in Settings.", "pin": True}), 401


def operator_stats(loan_hours):
    """Loans, on-time and late returns per card, for the operator board."""
    stats = {}
    for l in db_query("SELECT uid, taken_at, returned_at FROM loans"):
        st = stats.setdefault(l["uid"], {"loans": 0, "on_time": 0, "late": 0})
        st["loans"] += 1
        if l["returned_at"]:
            t0 = datetime.strptime(l["taken_at"], "%Y-%m-%d %H:%M:%S")
            t1 = datetime.strptime(l["returned_at"], "%Y-%m-%d %H:%M:%S")
            if (t1 - t0).total_seconds() <= loan_hours * 3600:
                st["on_time"] += 1
            else:
                st["late"] += 1
    return stats


def open_loan():
    return db_query(
        "SELECT * FROM loans WHERE kit=? AND returned_at IS NULL ORDER BY id DESC LIMIT 1",
        (KIT_NAME,), one=True)


# ---------------------------------------------------------------- message handling
def new_session():
    global session_counter
    session_counter += 1
    return f"L{session_counter}"


def handle_card(msg):
    """Decides who may open the door. Returns the reply to send to the STM32."""
    uid = str(msg.get("uid", "")).upper()
    present = bool(msg.get("present"))
    student = db_query("SELECT * FROM students WHERE uid=?", (uid,), one=True)
    loan = open_loan()

    if student is None:
        with state_lock:
            state["last_unknown_uid"] = uid
            state["pending"] = None
        log_event("DENY", f"Unknown card {uid} - register it on the dashboard")
        return {"cmd": "DENY", "reason": "UNKNOWN"}

    name = student["name"]
    # the OLED only has plain English letters: send a short ASCII name to the STM32
    oled_name = "".join(c for c in name if 32 <= ord(c) < 127 and c not in '"\\')[:10] or "OK"
    if loan is None and present:
        with state_lock:
            state["pending"] = {"type": "pickup", "uid": uid, "name": name,
                                "expires": time.time() + PICKUP_WINDOW}
        log_event("ALLOW_PICKUP", f"{name} tapped - door open, waiting for the kit to be taken")
        return {"cmd": "ALLOW_PICKUP", "session": new_session(), "name": oled_name}
    elif loan is not None and loan["uid"] == uid and not present:
        with state_lock:
            state["pending"] = {"type": "return", "uid": uid, "name": name,
                                "expires": time.time() + PICKUP_WINDOW}
        log_event("ALLOW_RETURN", f"{name} tapped - door open, waiting for the kit to be put back")
        return {"cmd": "ALLOW_RETURN", "session": new_session(), "name": oled_name}
    elif loan is not None and loan["uid"] != uid:
        log_event("DENY", f"{name} tapped, but the kit is with {loan['name']}")
        return {"cmd": "DENY", "reason": "BORROWED"}
    else:
        log_event("CHECK_SLOT", f"{name} tapped - records and slot do not match, check the slot")
        return {"cmd": "DENY", "reason": "CHECK_SLOT"}


def handle_status(msg):
    with state_lock:
        for key in ("present", "door", "door_cm", "temp_c", "humidity_pct", "water", "leak", "locked"):
            if key in msg:
                state[key] = msg[key]
        if msg.get("temp_c") is not None or msg.get("humidity_pct") is not None:
            t = time.time()
            history.append((t, msg.get("temp_c"), msg.get("humidity_pct")))
            while history and t - history[0][0] > HISTORY_SECONDS:
                history.popleft()
        pending = state["pending"]
        present = state["present"]

    if pending is None:
        return

    if pending["type"] == "pickup" and present is False:
        if open_loan() is None:          # one loan per session, even if lines repeat
            db_exec("INSERT INTO loans(uid, name, kit, taken_at) VALUES(?,?,?,?)",
                    (pending["uid"], pending["name"], KIT_NAME, now_str()))
            log_event("PICKUP_CONFIRMED", f"{pending['name']} took {KIT_NAME}")
        with state_lock:
            state["pending"] = None
    elif pending["type"] == "return" and present is True:
        loan = open_loan()
        if loan is not None:
            db_exec("UPDATE loans SET returned_at=? WHERE id=?", (now_str(), loan["id"]))
            log_event("RETURN_CONFIRMED", f"{pending['name']} returned {KIT_NAME}")
        with state_lock:
            state["pending"] = None


def check_pending_timeout():
    with state_lock:
        pending = state["pending"]
        if pending is None or time.time() < pending["expires"]:
            return
        state["pending"] = None
    if pending["type"] == "pickup":
        log_event("NO_PICKUP", f"{pending['name']} tapped but did not take the kit")
    else:
        log_event("NO_RETURN", f"{pending['name']} tapped but did not put the kit back")


def handle_line(line):
    """Handles one line from the STM32. Returns a reply line to send back, or None."""
    line = line.strip()
    if not line.startswith("{"):
        return None
    try:
        msg = json.loads(line)
    except json.JSONDecodeError:
        return None
    with state_lock:
        state["last_msg_time"] = time.time()
        state["serial_error"] = None
    event = msg.get("event")
    reply = None
    if event == "STATUS":
        handle_status(msg)
    elif event == "CARD_SCANNED":
        reply = handle_card(msg)
    check_pending_timeout()
    if reply is None:
        return None
    with state_lock:
        state["last_reply"] = reply
    return json.dumps(reply, separators=(",", ":")) + "\n"


# ---------------------------------------------------------------- serial reader (one thread only)
def serial_reader(port):
    try:
        import serial  # pyserial
    except ImportError:
        with state_lock:
            state["serial_error"] = "pyserial is not installed: run  python -m pip install pyserial"
        return
    while True:
        try:
            with serial.Serial(port, BAUD, timeout=1) as ser:
                with state_lock:
                    state["serial_error"] = None
                while True:
                    raw = ser.readline()
                    if raw:
                        reply = handle_line(raw.decode("utf-8", errors="ignore"))
                        if reply:
                            ser.write(reply.encode("ascii", errors="replace"))
                    else:
                        check_pending_timeout()
        except Exception as exc:  # port missing, cable pulled, port busy...
            with state_lock:
                state["serial_error"] = f"{port}: {exc}"
            time.sleep(2)


# ---------------------------------------------------------------- demo mode (no hardware)
demo_hw = {"present": True, "door": "CLOSED", "locked": True, "water": 4040, "unlocked_at": 0}


def demo_loop():
    while True:
        # same rule as the firmware: relock after 5 s, but only once the door is closed
        if not demo_hw["locked"] and time.time() - demo_hw["unlocked_at"] >= 5 and demo_hw["door"] == "CLOSED":
            demo_hw["locked"] = True
        temp = round(23 + random.uniform(-0.5, 0.5), 1)
        hum = int(55 + random.uniform(-3, 3))
        handle_line(json.dumps({
            "event": "STATUS", "present": demo_hw["present"], "door": demo_hw["door"],
            "door_cm": 5 if demo_hw["door"] == "CLOSED" else 24,
            "temp_c": temp, "humidity_pct": hum, "water": demo_hw["water"],
            "leak": demo_hw["water"] < 3500, "locked": demo_hw["locked"],
        }))
        time.sleep(2)


# ---------------------------------------------------------------- web pages and API
@app.route("/")
def index():
    return render_template("index.html", demo=DEMO, kit=KIT_NAME)


@app.route("/api/state")
def api_state():
    check_pending_timeout()
    with state_lock:
        s = dict(state)
        pending = dict(s["pending"]) if s["pending"] else None
    online = (time.time() - s["last_msg_time"]) < OFFLINE_AFTER
    limit = float(get_setting("humidity_limit", DEFAULT_HUMIDITY_LIMIT))
    loan_hours = float(get_setting("loan_hours", DEFAULT_LOAN_HOURS))
    loan = open_loan()
    if loan is not None:
        taken = datetime.strptime(loan["taken_at"], "%Y-%m-%d %H:%M:%S")
        minutes = int((datetime.now() - taken).total_seconds() // 60)
        loan["minutes_out"] = minutes
        loan["overdue"] = minutes > loan_hours * 60
        loan["minutes_left"] = int(loan_hours * 60 - minutes)
        loan["limit_minutes"] = int(loan_hours * 60)

    alerts = []
    if s["humidity_pct"] is not None and s["humidity_pct"] > limit:
        alerts.append(f"High humidity: {s['humidity_pct']}% (limit {limit:g}%)")
    if s["leak"]:
        alerts.append(f"Water detected on the locker floor (sensor {s['water']})")
    if s["temp_c"] is None and online:
        alerts.append("Temperature sensor (DHT11) has no reading yet")
    if loan is not None and loan["overdue"]:
        alerts.append(f"{loan['name']} has had the kit for {loan['minutes_out'] // 60} h {loan['minutes_out'] % 60} min (limit {loan_hours:g} h)")

    # reconciliation: physical slot vs records (only when nobody is mid-transaction)
    notice = None
    if online and pending is None and s["present"] is not None:
        if loan is not None and s["present"]:
            notice = f"Check Slot: the kit is in the slot, but the record says {loan['name']} has it."
        elif loan is None and not s["present"]:
            notice = "Check Slot: the slot is empty, but no loan is recorded."

    if pending:
        pending["seconds_left"] = max(0, int(pending["expires"] - time.time()))
        pending["window"] = PICKUP_WINDOW
        pending.pop("expires", None)

    with state_lock:
        hist = list(history)
    # one point every ~10 s keeps the graph light
    step = max(1, len(hist) // 60)
    graph = [{"t": int(h[0] * 1000), "temp": h[1], "hum": h[2]} for h in hist[::step]]
    if hist and (not graph or graph[-1]["t"] != int(hist[-1][0] * 1000)):
        graph.append({"t": int(hist[-1][0] * 1000), "temp": hist[-1][1], "hum": hist[-1][2]})

    # operator board: XP = 100 per on-time return, 30 per late one
    ops = operator_stats(loan_hours)
    students = db_query("SELECT * FROM students ORDER BY name")
    for st in students:
        o = ops.get(st["uid"], {"loans": 0, "on_time": 0, "late": 0})
        st.update(o)
        st["xp"] = o["on_time"] * 100 + o["late"] * 30
        st["holding"] = loan is not None and loan["uid"] == st["uid"]
    students.sort(key=lambda st: (-st["xp"], st["name"].lower()))

    today = datetime.now().strftime("%Y-%m-%d")
    stats = {
        "loans_today": db_query("SELECT COUNT(*) AS n FROM loans WHERE taken_at LIKE ?", (today + "%",), one=True)["n"],
        "loans_total": db_query("SELECT COUNT(*) AS n FROM loans", one=True)["n"],
        "cards": db_query("SELECT COUNT(*) AS n FROM students", one=True)["n"],
    }

    return jsonify({
        "demo": DEMO,
        "history": graph,
        "stats": stats,
        "loan_hours": loan_hours,
        "door_cm": s["door_cm"],
        "kit": KIT_NAME,
        "port": s["port"],
        "online": online,
        "serial_error": s["serial_error"],
        "last_msg": datetime.fromtimestamp(s["last_msg_time"]).strftime("%H:%M:%S") if s["last_msg_time"] else None,
        "present": s["present"], "door": s["door"], "locked": s["locked"],
        "temp_c": s["temp_c"], "humidity_pct": s["humidity_pct"],
        "water": s["water"], "leak": s["leak"],
        "humidity_limit": limit,
        "borrower": loan,
        "pending": pending,
        "last_event": s["last_event"], "last_event_time": s["last_event_time"],
        "last_unknown_uid": s["last_unknown_uid"],
        "last_reply": s["last_reply"],
        "alerts": alerts,
        "notice": notice,
        "loans": db_query("SELECT * FROM loans ORDER BY id DESC LIMIT 25"),
        "events": db_query("SELECT * FROM events ORDER BY id DESC LIMIT 25"),
        "students": students,
        "pin_required": bool(ADMIN_PIN),
    })


@app.route("/api/students", methods=["POST"])
def api_add_student():
    if not pin_ok():
        return pin_refused()
    data = request.get_json(force=True)
    uid = str(data.get("uid", "")).strip().upper().replace(" ", "")
    name = str(data.get("name", "")).strip()
    sid = str(data.get("student_id", "")).strip()
    if not uid or not name:
        return jsonify({"ok": False, "error": "Card UID and name are required"}), 400
    db_exec("INSERT OR REPLACE INTO students(uid, name, student_id, created_at) VALUES(?,?,?,?)",
            (uid, name, sid, now_str()))
    log_event("REGISTER", f"Card {uid} registered to {name}")
    with state_lock:
        if state["last_unknown_uid"] == uid:
            state["last_unknown_uid"] = None
    return jsonify({"ok": True})


@app.route("/api/students/<uid>", methods=["DELETE"])
def api_delete_student(uid):
    if not pin_ok():
        return pin_refused()
    db_exec("DELETE FROM students WHERE uid=?", (uid.upper(),))
    log_event("REGISTER", f"Card {uid.upper()} removed")
    return jsonify({"ok": True})


@app.route("/api/settings", methods=["POST"])
def api_settings():
    if not pin_ok():
        return pin_refused()
    data = request.get_json(force=True)
    try:
        limit = float(data.get("humidity_limit"))
        hours = float(data.get("loan_hours", DEFAULT_LOAN_HOURS))
    except (TypeError, ValueError):
        return jsonify({"ok": False, "error": "Enter numbers for the humidity limit and loan hours"}), 400
    if not (0 <= limit <= 100) or hours <= 0:
        return jsonify({"ok": False, "error": "Humidity is 0-100 %, loan hours must be above 0"}), 400
    db_exec("INSERT OR REPLACE INTO settings(key, value) VALUES('humidity_limit', ?)", (str(limit),))
    db_exec("INSERT OR REPLACE INTO settings(key, value) VALUES('loan_hours', ?)", (str(hours),))
    return jsonify({"ok": True})


@app.route("/loans.csv")
def loans_csv():
    out = io.StringIO()
    w = csv.writer(out)
    w.writerow(["Loan", "Student", "Student ID", "Card UID", "Kit", "Taken", "Returned"])
    rows = db_query("""SELECT l.id, l.name, s.student_id, l.uid, l.kit, l.taken_at, l.returned_at
                       FROM loans l LEFT JOIN students s ON s.uid = l.uid ORDER BY l.id""")
    for r in rows:
        w.writerow([r["id"], r["name"], r["student_id"] or "", r["uid"], r["kit"], r["taken_at"], r["returned_at"] or ""])
    name = "labmate_demo_loans.csv" if DEMO else "labmate_loans.csv"
    return Response("\ufeff" + out.getvalue(), mimetype="text/csv",
                    headers={"Content-Disposition": f"attachment; filename={name}"})


# demo-only controls (pretend to be the locker)
@app.route("/api/demo/<action>", methods=["POST"])
def api_demo(action):
    if not DEMO:
        return jsonify({"ok": False, "error": "Demo mode is off"}), 400
    data = request.get_json(silent=True) or {}
    if action == "tap":
        uid = str(data.get("uid", "AA45CC06")).upper()
        reply = handle_line(json.dumps({"event": "CARD_SCANNED", "uid": uid, "kit": KIT_NAME,
                                        "present": demo_hw["present"]}))
        if reply and '"ALLOW' in reply:          # the demo locker opens like the real one
            demo_hw["locked"] = False
            demo_hw["unlocked_at"] = time.time()
    elif action == "kit":
        demo_hw["present"] = not demo_hw["present"]
    elif action == "door":
        demo_hw["door"] = "OPEN" if demo_hw["door"] == "CLOSED" else "CLOSED"
    elif action == "water":
        demo_hw["water"] = 2800 if demo_hw["water"] >= 3500 else 4040
    else:
        return jsonify({"ok": False, "error": "Unknown action"}), 400
    # push one STATUS right away so the page reacts at once
    handle_line(json.dumps({"event": "STATUS", "present": demo_hw["present"], "door": demo_hw["door"],
                            "door_cm": 5 if demo_hw["door"] == "CLOSED" else 24, "locked": demo_hw["locked"],
                            "water": demo_hw["water"], "leak": demo_hw["water"] < 3500}))
    return jsonify({"ok": True})


# ---------------------------------------------------------------- start
def main():
    global DB_PATH, DEMO, ADMIN_PIN
    parser = argparse.ArgumentParser(description="NSU LabMate dashboard")
    parser.add_argument("--port", default=os.environ.get("LABMATE_PORT", "COM13"),
                        help="serial port of the USB adapter, e.g. COM13 or /dev/ttyUSB0")
    parser.add_argument("--demo", action="store_true", help="run without hardware")
    parser.add_argument("--web-port", type=int, default=5000, help="web page port")
    parser.add_argument("--host", default="127.0.0.1",
                        help="0.0.0.0 lets phones on the same Wi-Fi open the page (set --pin too)")
    parser.add_argument("--pin", default=os.environ.get("LABMATE_PIN", ""),
                        help="admin PIN needed to add/remove cards and change settings")
    args = parser.parse_args()

    DEMO = args.demo
    ADMIN_PIN = str(args.pin).strip()
    DB_PATH = os.path.join(BASE_DIR, "labmate_demo.db" if DEMO else "labmate.db")   # demo never touches live records
    db_init()
    state["port"] = "DEMO" if DEMO else args.port

    if DEMO:
        threading.Thread(target=demo_loop, daemon=True).start()
        print("Demo mode: no hardware, records go to labmate_demo.db")
    else:
        threading.Thread(target=serial_reader, args=(args.port,), daemon=True).start()
        print(f"Reading the locker on {args.port} at {BAUD} baud")

    print(f"Database: {DB_PATH}")
    if ADMIN_PIN:
        print("Admin PIN is on: cards and settings need the PIN")
    print(f"Open http://127.0.0.1:{args.web_port} in your browser")
    if args.host != "127.0.0.1":
        print(f"Other devices on this network: http://<this laptop's IP>:{args.web_port}")
    # use_reloader=False keeps exactly ONE serial reader thread
    app.run(host=args.host, port=args.web_port, debug=False, use_reloader=False)


if __name__ == "__main__":
    main()
