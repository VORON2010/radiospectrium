#!/usr/bin/env python3
"""Сервер для BLACK BOX: принимает журнал с устройств и показывает его в браузере телефона.

    python server.py                       # порт 8080, база blackbox.db рядом
    python server.py --port 9000 --token s3cret --password view123

Только стандартная библиотека Python 3.8+. Устройство шлёт:
    POST /api/upload   строки JSON (журнал), заголовки X-Device и X-Token
    POST /api/live     текущее состояние раз в 5 секунд
"""
import argparse
import base64
import csv
import io
import json
import os
import sqlite3
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
KINDS = ("sys", "wifi", "ble", "alert", "sig", "sub", "gps", "spec", "pkt")

db_lock = threading.Lock()
live = {}          # устройство -> (время приёма, состояние)
args = None


def db():
    con = sqlite3.connect(args.db, check_same_thread=False)
    con.row_factory = sqlite3.Row
    return con


def init_db(con):
    con.executescript("""
    create table if not exists events(
        id integer primary key,
        device text not null,
        t integer,              -- UTC с устройства (по GPS) или время приёма
        ms integer,             -- миллисекунды с включения устройства
        kind text not null,
        lat real, lon real,
        data text,
        got integer not null    -- когда пришло на сервер
    );
    create index if not exists ev_dev on events(device, id);
    create index if not exists ev_kind on events(kind, id);
    create table if not exists devices(
        name text primary key,
        board text,
        first integer,
        last integer,
        events integer default 0
    );
    """)
    con.commit()


def store(con, device, board, body):
    now = int(time.time())
    rows = []
    for line in body.splitlines():
        line = line.strip()
        if not line:
            continue
        try:
            e = json.loads(line)
        except ValueError:
            continue
        kind = e.get("k", "sys")
        if kind not in KINDS:
            kind = "sys"
        t = e.get("t") or now
        rows.append((device, t, e.get("ms", 0), kind, e.get("lat"), e.get("lon"),
                     json.dumps(e.get("d", {}), ensure_ascii=False), now))
    with db_lock:
        con.executemany("insert into events(device,t,ms,kind,lat,lon,data,got) values(?,?,?,?,?,?,?,?)", rows)
        con.execute("""insert into devices(name,board,first,last,events) values(?,?,?,?,?)
                       on conflict(name) do update set last=excluded.last, board=coalesce(excluded.board, board),
                       events=events+excluded.events""", (device, board, now, now, len(rows)))
        con.commit()
    return len(rows)


def query_events(con, q):
    sql = "select * from events where 1=1"
    p = []
    if q.get("device"):
        sql += " and device=?"
        p.append(q["device"])
    if q.get("kind") and q["kind"] != "all":
        sql += " and kind=?"
        p.append(q["kind"])
    if q.get("q"):
        sql += " and data like ?"
        p.append("%" + q["q"] + "%")
    if q.get("before"):
        sql += " and id<?"
        p.append(int(q["before"]))
    sql += " order by id desc limit ?"
    p.append(min(int(q.get("limit", 200)), 2000))
    out = []
    for r in con.execute(sql, p):
        d = dict(r)
        d["data"] = json.loads(d["data"] or "{}")
        out.append(d)
    return out


def aggregate(con, kind, key, device):
    """Сети или BLE-устройства: одна строка на адрес, лучший сигнал и где он был."""
    sql = "select t, lat, lon, data from events where kind=?"
    p = [kind]
    if device:
        sql += " and device=?"
        p.append(device)
    acc = {}
    for t, lat, lon, data in con.execute(sql + " order by id", p):
        d = json.loads(data or "{}")
        k = d.get(key)
        if not k:
            continue
        a = acc.get(k)
        if a is None:
            a = acc[k] = dict(d, first=t, last=t, seen=0, best=-200, lat=None, lon=None)
        a["seen"] += 1
        a["last"] = t
        for f in ("ssid", "name", "vendor", "kind", "sec", "ch"):
            if d.get(f):
                a[f] = d[f]
        r = d.get("rssi", -200)
        if r > a["best"]:
            a["best"] = r
            if lat is not None:
                a["lat"], a["lon"] = lat, lon
    return sorted(acc.values(), key=lambda a: -a["best"])


def wigle_csv(con, device):
    out = io.StringIO()
    out.write("WigleWifi-1.4,appRelease=4.0,model=BLACKBOX,release=4.0,device=%s,display=,board=,brand=BLACKBOX\n" % (device or "all"))
    w = csv.writer(out, lineterminator="\n")
    w.writerow(["MAC", "SSID", "AuthMode", "FirstSeen", "Channel", "RSSI", "CurrentLatitude", "CurrentLongitude",
                "AltitudeMeters", "AccuracyMeters", "Type"])
    auth = {"OPEN": "[ESS]", "WEP": "[WEP][ESS]", "WPA": "[WPA-PSK-TKIP][ESS]", "WPA2": "[WPA2-PSK-CCMP][ESS]",
            "WPA3": "[WPA3-SAE-CCMP][ESS]", "ENT": "[WPA2-EAP-CCMP][ESS]"}
    for n in aggregate(con, "wifi", "bssid", device):
        if n["lat"] is None:
            continue
        w.writerow([n["bssid"], n.get("ssid", ""), auth.get(n.get("sec"), "[ESS]"),
                    time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime(n["first"])), n.get("ch", 0), n["best"],
                    "%.6f" % n["lat"], "%.6f" % n["lon"], 0, 10, "WIFI"])
    return out.getvalue()


class Handler(BaseHTTPRequestHandler):
    server_version = "blackbox/4.0"

    def log_message(self, fmt, *a):
        if args.verbose:
            super().log_message(fmt, *a)

    def send(self, code, body, ctype="application/json", extra=None):
        if isinstance(body, (dict, list)):
            body = json.dumps(body, ensure_ascii=False)
        if isinstance(body, str):
            body = body.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(body)

    def viewer_ok(self):
        if not args.password:
            return True
        h = self.headers.get("Authorization", "")
        if h.startswith("Basic "):
            try:
                if base64.b64decode(h[6:]).decode().split(":", 1)[1] == args.password:
                    return True
            except (ValueError, IndexError):
                pass
        self.send(401, "password needed", "text/plain", {"WWW-Authenticate": 'Basic realm="blackbox"'})
        return False

    def do_POST(self):
        u = urlparse(self.path)
        if args.token and self.headers.get("X-Token", "") != args.token:
            return self.send(403, {"error": "bad token"})
        n = int(self.headers.get("Content-Length", 0))
        if n > 4 * 1024 * 1024:
            return self.send(413, {"error": "too big"})
        body = self.rfile.read(n).decode("utf-8", "replace")
        device = (self.headers.get("X-Device") or "unknown")[:32]
        if u.path == "/api/upload":
            con = self.server.con
            k = store(con, device, self.headers.get("X-Board"), body)
            return self.send(200, {"ok": True, "stored": k})
        if u.path == "/api/live":
            try:
                live[device] = (time.time(), json.loads(body))
            except ValueError:
                return self.send(400, {"error": "bad json"})
            return self.send(200, {"ok": True})
        self.send(404, {"error": "not found"})

    def do_GET(self):
        if not self.viewer_ok():
            return
        u = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(u.query).items()}
        con = self.server.con
        dev = q.get("device")
        if u.path in ("/", "/index.html"):
            with open(os.path.join(HERE, "dashboard.html"), "rb") as f:
                return self.send(200, f.read(), "text/html; charset=utf-8")
        if u.path == "/api/devices":
            out = []
            for r in con.execute("select * from devices order by last desc"):
                d = dict(r)
                lv = live.get(d["name"])
                d["liveAge"] = int(time.time() - lv[0]) if lv else None
                d["counts"] = {k: c for k, c in con.execute(
                    "select kind, count(*) from events where device=? group by kind", (d["name"],))}
                out.append(d)
            for name, (at, st) in live.items():
                if not any(d["name"] == name for d in out):
                    out.append({"name": name, "board": st.get("board"), "liveAge": int(time.time() - at), "counts": {}})
            return self.send(200, out)
        if u.path == "/api/live":
            lv = live.get(dev) if dev else (max(live.values(), key=lambda x: x[0]) if live else None)
            if not lv:
                return self.send(200, None)
            return self.send(200, dict(lv[1], age=int(time.time() - lv[0])))
        if u.path == "/api/events":
            with db_lock:
                return self.send(200, query_events(con, q))
        if u.path == "/api/nets":
            with db_lock:
                return self.send(200, aggregate(con, "wifi", "bssid", dev))
        if u.path == "/api/ble":
            with db_lock:
                return self.send(200, aggregate(con, "ble", "addr", dev))
        if u.path == "/api/track":
            sql = "select t, lat, lon, kind from events where lat is not null"
            p = []
            if dev:
                sql += " and device=?"
                p.append(dev)
            with db_lock:
                pts = [dict(r) for r in con.execute(sql + " order by id desc limit 5000", p)]
            return self.send(200, pts)
        if u.path == "/export/wigle.csv":
            with db_lock:
                return self.send(200, wigle_csv(con, dev), "text/csv",
                                 {"Content-Disposition": 'attachment; filename="blackbox-wigle.csv"'})
        if u.path == "/export/events.jsonl":
            with db_lock:
                rows = query_events(con, dict(q, limit=q.get("limit", 2000)))
            body = "\n".join(json.dumps(r, ensure_ascii=False) for r in reversed(rows)) + "\n"
            return self.send(200, body, "application/x-ndjson",
                             {"Content-Disposition": 'attachment; filename="blackbox-events.jsonl"'})
        self.send(404, {"error": "not found"})


def main():
    global args
    ap = argparse.ArgumentParser(description="BLACK BOX server")
    ap.add_argument("--port", type=int, default=8080)
    ap.add_argument("--host", default="0.0.0.0")
    ap.add_argument("--db", default=os.path.join(HERE, "blackbox.db"))
    ap.add_argument("--token", default=os.environ.get("BB_TOKEN", ""), help="такой же токен вписать в настройки устройства")
    ap.add_argument("--password", default=os.environ.get("BB_PASSWORD", ""), help="пароль на просмотр (логин любой)")
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    srv = ThreadingHTTPServer((args.host, args.port), Handler)
    srv.con = db()
    init_db(srv.con)
    print("BLACK BOX server on http://%s:%d  (db %s)" % (args.host, args.port, args.db))
    if not args.token:
        print("  no --token: anyone in the network can upload")
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
