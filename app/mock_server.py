#!/usr/bin/env python3
"""
FarmGuard Mock Master Server (Python 3 stdlib only).
Serves app/index.html on http://localhost:8080 and mirrors the ESP8266 REST API v1.
Includes /_sim/* endpoints and optional TTY commands for testing without hardware.
"""

import argparse
import json
import os
import random
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

APP_DIR = os.path.dirname(os.path.abspath(__file__))
INDEX_PATH = os.path.join(APP_DIR, "index.html")

CONFIG = {
    "hardwareRev": "1.0",
    "firmwareVersion": "1.0.0-mock",
    "protocolVersion": 1,
    "arena": {"widthM": 6.0, "depthM": 3.8},
    "sensing": {"defaultTrip": 450, "defaultOk": 550, "minContrast": 150},
    "nodes": [
        {"id": 1, "name": "N1", "role": "master", "board": "NodeMCU v2 (ESP8266)", "senses": "B4", "emitsTo": 2, "x": 0.0, "y": 0.0},
        {"id": 2, "name": "N2", "role": "node",   "board": "Arduino Nano",        "senses": "B1", "emitsTo": 3, "x": 6.0, "y": 0.0},
        {"id": 3, "name": "N3", "role": "node",   "board": "Arduino Nano",        "senses": "B2", "emitsTo": 4, "x": 6.0, "y": 3.8},
        {"id": 4, "name": "N4", "role": "node",   "board": "Arduino Micro",       "senses": "B3", "emitsTo": 1, "x": 0.0, "y": 3.8},
    ],
    "beams": [
        {"id": "B1", "from": 1, "to": 2, "sensedBy": 2},
        {"id": "B2", "from": 2, "to": 3, "sensedBy": 3},
        {"id": "B3", "from": 3, "to": 4, "sensedBy": 4},
        {"id": "B4", "from": 4, "to": 1, "sensedBy": 1},
    ],
}

NODE_BY_ID = {n["id"]: n for n in CONFIG["nodes"]}
BEAM_BY_ID = {b["id"]: b for b in CONFIG["beams"]}
BEAM_BY_NODE = {b["sensedBy"]: b["id"] for b in CONFIG["beams"]}


class MasterSim:
    """Thread-safe FarmGuard Master state machine and simulator."""

    def __init__(self, pin: str = "1234"):
        self.lock = threading.RLock()
        self.pin = pin
        self.start_mono = time.monotonic()
        self.epoch_offset_ms = int(time.time() * 1000) - self._uptime_ms()
        self.reset()

    def _uptime_ms(self) -> int:
        return int((time.monotonic() - self.start_mono) * 1000)

    def _now_epoch_ms(self) -> int:
        return self._uptime_ms() + self.epoch_offset_ms

    def reset(self):
        with self.lock:
            now_mono = time.monotonic()
            self.seq = 1
            self.system = "ARMED"
            self.siren = False
            self.muted = False
            self.alarm_started_mono = 0.0
            self.all_ok_since_mono = 0.0
            self.siren_test_until_mono = 0.0
            self.align_node = 0
            self.align_until_mono = 0.0
            self.cal = {
                "node": 0, "step": "idle", "status": "idle", "message": "",
                "alignedAvg": 0, "blockedAvg": 0, "trip": 0, "ok": 0,
            }
            self.cal_pending_until = 0.0
            self.cal_pending_step = ""
            self.cal_fail_nodes = set()

            self.nodes = {}
            for nid in (1, 2, 3, 4):
                self.nodes[nid] = {
                    "id": nid,
                    "online": True,
                    "sim_offline": False,
                    "last_hb_mono": now_mono,
                    "base_adc": 790 + nid * 8,
                    "adc": 790 + nid * 8,
                    "trip": 450,
                    "ok": 550,
                    "raw_tripped": False,
                    "trip_started_mono": 0.0,
                }

            self.beams = {}
            for b in CONFIG["beams"]:
                self.beams[b["id"]] = {
                    "id": b["id"],
                    "enabled": True,
                    "obstructed": False,
                    "state": "OK",
                }

            self.intrusions = 0
            self.crc_errors = 0
            self.rx_packets = 120
            self.tx_packets = 4
            self.dedup_drops = 8
            self.unknown_frames = 0
            self.events = []
            self.next_event_id = 1
            self._log_event("BOOT", "", 1, 0, "Master booted (mock)")
            self._log_event("ARMED", "", 1, 0, "System armed")

    def _log_event(self, ev_type: str, beam: str, node: int, duration_ms: int, detail: str):
        ev = {
            "id": self.next_event_id,
            "tsMs": self._now_epoch_ms(),
            "uptimeMs": self._uptime_ms(),
            "type": ev_type,
            "beam": beam,
            "node": node,
            "durationMs": duration_ms,
            "detail": detail,
        }
        self.next_event_id += 1
        self.events.append(ev)
        if len(self.events) > 200:
            self.events = self.events[-200:]

    def tick(self):
        with self.lock:
            now_mono = time.monotonic()

            # Simulate heartbeats and realistic ADC jitter for online nodes
            for nid, nd in self.nodes.items():
                if not nd["sim_offline"]:
                    if now_mono - nd["last_hb_mono"] >= 1.2:
                        nd["last_hb_mono"] = now_mono
                        self.rx_packets += 1
                        if not nd["online"]:
                            nd["online"] = True
                            self._log_event("NODE_ONLINE", BEAM_BY_NODE[nid], nid, 0, f"Node N{nid} back online")
                            self.seq += 1
                    jitter = random.randint(-6, 6)
                    nd["adc"] = max(0, min(1023, nd["base_adc"] + jitter))
                else:
                    if nd["online"] and (now_mono - nd["last_hb_mono"] >= 3.0):
                        # Faster simulated timeout (3 s in mock vs 15 s on hardware) unless explicit
                        nd["online"] = False
                        self._log_event("NODE_OFFLINE", BEAM_BY_NODE[nid], nid, 0, f"Node N{nid} offline")
                        self.seq += 1

            # Auto-disable alignment mode after 120 s
            if self.align_node and now_mono >= self.align_until_mono:
                self.align_node = 0

            # Resolve pending calibration step
            if self.cal["status"] == "pending" and now_mono >= self.cal_pending_until:
                nid = self.cal["node"]
                nd = self.nodes.get(nid)
                if not nd or not nd["online"]:
                    self.cal["status"] = "error"
                    self.cal["message"] = f"Node N{nid} offline during calibration"
                elif self.cal_pending_step == "aligned":
                    aligned_val = nd["adc"]
                    self.cal["alignedAvg"] = aligned_val
                    self.cal["status"] = "aligned_ok"
                    self.cal["message"] = f"Aligned captured (avg {aligned_val}). Block beam and run Step 2."
                elif self.cal_pending_step == "blocked":
                    aligned_val = self.cal["alignedAvg"]
                    if nid in self.cal_fail_nodes:
                        blocked_val = max(0, aligned_val - 90)
                    elif nd["base_adc"] < aligned_val - 150:
                        blocked_val = nd["adc"]
                    else:
                        blocked_val = 210
                    self.cal["blockedAvg"] = blocked_val
                    contrast = aligned_val - blocked_val
                    if contrast < CONFIG["sensing"]["minContrast"]:
                        self.cal["status"] = "error"
                        self.cal["message"] = f"Contrast too low ({contrast} < 150). Check shielding/alignment."
                    else:
                        new_trip = int(round(blocked_val + 0.4 * contrast))
                        new_ok = int(round(blocked_val + 0.6 * contrast))
                        nd["trip"] = new_trip
                        nd["ok"] = new_ok
                        self.cal["trip"] = new_trip
                        self.cal["ok"] = new_ok
                        self.cal["status"] = "done"
                        self.cal["message"] = f"Calibrated N{nid}: trip={new_trip}, ok={new_ok}"
                        self._log_event("CALIBRATED", BEAM_BY_NODE[nid], nid, 0, f"N{nid} calibrated trip={new_trip} ok={new_ok}")
                self.seq += 1

            # Update beam states and alarm state machine
            any_tripped = False
            for bid, bm in self.beams.items():
                nid = BEAM_BY_ID[bid]["sensedBy"]
                nd = self.nodes[nid]
                prev_state = bm["state"]

                if not bm["enabled"]:
                    bm["state"] = "BYPASSED"
                    bm["obstructed"] = False
                    continue

                if not nd["online"]:
                    bm["state"] = "OFFLINE"
                    continue

                # Hysteresis check against node thresholds
                if not nd["raw_tripped"] and nd["adc"] < nd["trip"]:
                    nd["raw_tripped"] = True
                    nd["trip_started_mono"] = now_mono
                elif nd["raw_tripped"] and nd["adc"] > nd["ok"]:
                    nd["raw_tripped"] = False
                    dur = int((now_mono - nd["trip_started_mono"]) * 1000) if nd["trip_started_mono"] else 0
                    if prev_state == "TRIPPED":
                        self._log_event("RESTORED", bid, nid, dur, f"Beam {bid} restored ({dur} ms)")

                if nd["raw_tripped"]:
                    if bm["obstructed"]:
                        bm["state"] = "TRIPPED"
                    else:
                        bm["state"] = "TRIPPED"
                        any_tripped = True
                        if prev_state != "TRIPPED" and self.system in ("ARMED", "ALARM"):
                            self.intrusions += 1
                            self._log_event("INTRUSION", bid, nid, 0, f"Beam {bid} tripped (ADC {nd['adc']} < {nd['trip']})")
                            if self.system == "ARMED":
                                self.system = "ALARM"
                                self.alarm_started_mono = now_mono
                                self.muted = False
                                self.siren = True
                            elif self.system == "ALARM":
                                # Another beam tripped: extend siren and clear mute
                                self.alarm_started_mono = now_mono
                                self.muted = False
                                self.siren = True
                            self.all_ok_since_mono = 0.0
                            self.seq += 1
                else:
                    bm["obstructed"] = False
                    bm["state"] = "OK"

                if prev_state != bm["state"]:
                    self.seq += 1

            # Siren & alarm timers
            siren_test_active = now_mono < self.siren_test_until_mono
            if self.system == "ALARM":
                elapsed_alarm = now_mono - self.alarm_started_mono
                if not any_tripped:
                    if self.all_ok_since_mono == 0.0:
                        self.all_ok_since_mono = now_mono
                    # All beams OK and 3 s elapsed -> siren off
                    if elapsed_alarm >= 3.0:
                        self.siren = False
                    # Auto-clear ALARM 10 s after all beams OK
                    if now_mono - self.all_ok_since_mono >= 10.0:
                        self.system = "ARMED"
                        self.siren = False
                        self.muted = False
                        self.all_ok_since_mono = 0.0
                        self.seq += 1
                else:
                    self.all_ok_since_mono = 0.0
                    if elapsed_alarm >= 30.0:
                        self.siren = False
                    elif not self.muted:
                        self.siren = True
            else:
                self.siren = False

            if siren_test_active:
                self.siren = True

    def get_state(self) -> dict:
        self.tick()
        with self.lock:
            now_mono = time.monotonic()
            nodes_out = []
            offline_count = 0
            for nid in (1, 2, 3, 4):
                nd = self.nodes[nid]
                age_ms = int((now_mono - nd["last_hb_mono"]) * 1000)
                if not nd["online"]:
                    offline_count += 1
                nodes_out.append({
                    "id": nid,
                    "online": nd["online"],
                    "ageMs": age_ms,
                    "adc": nd["adc"],
                    "trip": nd["trip"],
                    "ok": nd["ok"],
                })

            beams_out = []
            bypassed_count = 0
            for b in CONFIG["beams"]:
                bm = self.beams[b["id"]]
                if not bm["enabled"]:
                    bypassed_count += 1
                beams_out.append({
                    "id": bm["id"],
                    "state": bm["state"],
                    "enabled": bm["enabled"],
                    "obstructed": bm["obstructed"],
                })

            return {
                "seq": self.seq,
                "system": self.system,
                "siren": self.siren,
                "muted": self.muted,
                "uptimeMs": self._uptime_ms(),
                "epochMs": self._now_epoch_ms(),
                "alignNode": self.align_node,
                "cal": dict(self.cal),
                "nodes": nodes_out,
                "beams": beams_out,
                "counts": {
                    "intrusions": self.intrusions,
                    "offlineNodes": offline_count,
                    "bypassedBeams": bypassed_count,
                },
                "recentEvents": list(reversed(self.events[-5:])),
            }

    def get_events(self, since: int = 0) -> dict:
        with self.lock:
            filtered = [e for e in self.events if e["id"] > since]
            latest_id = self.events[-1]["id"] if self.events else 0
            return {"latestId": latest_id, "total": len(self.events), "events": filtered}

    def get_diag(self) -> dict:
        self.tick()
        with self.lock:
            return {
                "firmwareVersion": CONFIG["firmwareVersion"],
                "hardwareRev": CONFIG["hardwareRev"],
                "protocolVersion": CONFIG["protocolVersion"],
                "uptimeMs": self._uptime_ms(),
                "freeHeap": 28416 - random.randint(0, 256),
                "minFreeHeap": 24120,
                "heapFragPct": 6,
                "resetReason": "Mock Server",
                "crcErrors": self.crc_errors,
                "rxPackets": self.rx_packets,
                "txPackets": self.tx_packets,
                "dedupDrops": self.dedup_drops,
                "unknownFrames": self.unknown_frames,
                "sirenActive": self.siren,
                "wifiClients": 1,
            }

    # --- Control operations ---
    def cmd_arm(self):
        self.tick()
        with self.lock:
            self.system = "ARMED"
            self.siren = False
            self.muted = False
            self.all_ok_since_mono = 0.0
            for bid, bm in self.beams.items():
                nid = BEAM_BY_ID[bid]["sensedBy"]
                nd = self.nodes[nid]
                bm["obstructed"] = bm["enabled"] and nd["online"] and nd["raw_tripped"]
            self._log_event("ARMED", "", 1, 0, "System armed")
            self.seq += 1
            return 200, {"ok": True, "system": self.system}

    def cmd_disarm(self):
        with self.lock:
            self.system = "DISARMED"
            self.siren = False
            self.muted = False
            self.siren_test_until_mono = 0.0
            for bm in self.beams.values():
                bm["obstructed"] = False
            self._log_event("DISARMED", "", 1, 0, "System disarmed")
            self.seq += 1
            return 200, {"ok": True, "system": self.system}

    def cmd_mute(self):
        with self.lock:
            if self.system != "ALARM":
                return 409, {"error": "not_in_alarm", "message": "System is not in ALARM state"}
            self.muted = True
            self.siren = False
            self._log_event("MUTED", "", 1, 0, "Siren muted by operator")
            self.seq += 1
            return 200, {"ok": True, "muted": True}

    def cmd_ack(self):
        self.tick()
        with self.lock:
            tripped = [b["id"] for b in self.beams.values() if b["enabled"] and b["state"] == "TRIPPED"]
            if tripped:
                return 409, {"error": "beam_tripped", "message": f"Cannot acknowledge while beam(s) tripped: {', '.join(tripped)}"}
            if self.system == "ALARM":
                self.system = "ARMED"
                self.siren = False
                self.muted = False
                self.all_ok_since_mono = 0.0
                self._log_event("ACK", "", 1, 0, "Alarm acknowledged")
                self.seq += 1
            return 200, {"ok": True, "system": self.system}

    def cmd_siren_test(self):
        with self.lock:
            self.siren_test_until_mono = time.monotonic() + 1.0
            self.siren = True
            self._log_event("SIREN_TEST", "", 1, 1000, "Siren test 1000 ms")
            self.seq += 1
            return 200, {"ok": True, "durationMs": 1000}

    def cmd_beam_toggle(self, beam_id: str, enabled: bool):
        with self.lock:
            if beam_id not in self.beams:
                return 404, {"error": "not_found", "message": f"Unknown beam {beam_id}"}
            self.beams[beam_id]["enabled"] = bool(enabled)
            self.beams[beam_id]["obstructed"] = False
            nid = BEAM_BY_ID[beam_id]["sensedBy"]
            state_word = "enabled" if enabled else "bypassed"
            self._log_event("BYPASS", beam_id, nid, 0, f"Beam {beam_id} {state_word}")
            self.seq += 1
            return 200, {"ok": True, "id": beam_id, "enabled": bool(enabled)}

    def cmd_align(self, node_id: int, on: bool):
        with self.lock:
            if node_id not in self.nodes:
                return 400, {"error": "bad_request", "message": f"Unknown node {node_id}"}
            self.align_node = node_id if on else 0
            self.align_until_mono = time.monotonic() + 120.0 if on else 0.0
            if node_id != 1:
                self.tx_packets += 1
            self.seq += 1
            return 200, {"ok": True, "alignNode": self.align_node}

    def cmd_calibrate(self, node_id: int, step: str):
        self.tick()
        with self.lock:
            if node_id not in self.nodes:
                return 400, {"error": "bad_request", "message": f"Unknown node {node_id}"}
            if step not in ("aligned", "blocked"):
                return 400, {"error": "bad_request", "message": "step must be 'aligned' or 'blocked'"}
            if step == "blocked" and (self.cal["node"] != node_id or self.cal["status"] != "aligned_ok"):
                return 409, {"error": "invalid_step", "message": "Run 'aligned' step first for this node"}
            if step == "aligned":
                self.cal = {
                    "node": node_id, "step": "aligned", "status": "pending",
                    "message": f"Sampling aligned reading on N{node_id}...",
                    "alignedAvg": 0, "blockedAvg": 0, "trip": 0, "ok": 0,
                }
            else:
                self.cal["step"] = "blocked"
                self.cal["status"] = "pending"
                self.cal["message"] = f"Sampling blocked reading on N{node_id}..."
            self.cal_pending_step = step
            self.cal_pending_until = time.monotonic() + 0.5
            if node_id != 1:
                self.tx_packets += 1
            self.seq += 1
            return 200, {"ok": True, "node": node_id, "step": step, "status": "pending"}

    def cmd_time(self, epoch_ms: int):
        with self.lock:
            self.epoch_offset_ms = int(epoch_ms) - self._uptime_ms()
            return 200, {"ok": True, "epochMs": self._now_epoch_ms()}

    def cmd_clear_events(self):
        with self.lock:
            self.events.clear()
            self.seq += 1
            return 200, {"ok": True, "cleared": True}

    # --- Simulation controls (mock only) ---
    def sim_trip(self, beam_id: str, tripped: bool):
        with self.lock:
            if beam_id not in BEAM_BY_ID:
                return 404, {"error": "not_found", "message": f"Unknown beam {beam_id}"}
            nid = BEAM_BY_ID[beam_id]["sensedBy"]
            self.nodes[nid]["base_adc"] = 210 if tripped else (790 + nid * 8)
            self.nodes[nid]["adc"] = self.nodes[nid]["base_adc"]
        self.tick()
        return 200, {"ok": True, "beam": beam_id, "tripped": tripped}

    def sim_offline(self, node_id: int, offline: bool):
        with self.lock:
            if node_id not in self.nodes:
                return 404, {"error": "not_found", "message": f"Unknown node {node_id}"}
            nd = self.nodes[node_id]
            nd["sim_offline"] = bool(offline)
            if offline:
                nd["last_hb_mono"] = time.monotonic() - 16.0
                nd["online"] = False
                self._log_event("NODE_OFFLINE", BEAM_BY_NODE[node_id], node_id, 0, f"Node N{node_id} offline (simulated)")
            else:
                nd["last_hb_mono"] = time.monotonic()
                nd["online"] = True
                self._log_event("NODE_ONLINE", BEAM_BY_NODE[node_id], node_id, 0, f"Node N{node_id} online (simulated)")
            self.seq += 1
        self.tick()
        return 200, {"ok": True, "node": node_id, "offline": bool(offline)}

    def sim_cal_fail(self, node_id: int, fail: bool):
        with self.lock:
            if node_id not in self.nodes:
                return 404, {"error": "not_found", "message": f"Unknown node {node_id}"}
            if fail:
                self.cal_fail_nodes.add(node_id)
            else:
                self.cal_fail_nodes.discard(node_id)
            return 200, {"ok": True, "node": node_id, "calFail": bool(fail)}

    def sim_adc(self, node_id: int, adc: int):
        with self.lock:
            if node_id not in self.nodes:
                return 404, {"error": "not_found", "message": f"Unknown node {node_id}"}
            self.nodes[node_id]["base_adc"] = max(0, min(1023, int(adc)))
            self.nodes[node_id]["adc"] = self.nodes[node_id]["base_adc"]
        self.tick()
        return 200, {"ok": True, "node": node_id, "adc": self.nodes[node_id]["adc"]}


def make_handler(sim: MasterSim):
    class FarmGuardHandler(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.1"

        def log_message(self, fmt, *args):
            # Quiet polling logs so terminal remains readable
            if args and "/api/v1/state" in str(args[0]):
                return
            sys.stderr.write(f"[HTTP] {self.address_string()} - {fmt % args}\n")

        def _send_json(self, code: int, payload: dict):
            raw = json.dumps(payload, separators=(",", ":")).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(raw)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(raw)

        def _read_json(self) -> dict:
            length = int(self.headers.get("Content-Length", "0") or 0)
            if length <= 0:
                return {}
            raw = self.rfile.read(length)
            try:
                data = json.loads(raw.decode("utf-8"))
                return data if isinstance(data, dict) else {}
            except Exception:
                return None

        def _check_pin(self) -> bool:
            pin = self.headers.get("X-FG-PIN", "")
            if pin != sim.pin:
                self._send_json(401, {"error": "unauthorized", "message": "Invalid or missing X-FG-PIN"})
                return False
            return True

        def do_GET(self):
            parsed = urlparse(self.path)
            path = parsed.path
            qs = parse_qs(parsed.query)

            if path in ("/", "/index.html"):
                try:
                    with open(INDEX_PATH, "rb") as f:
                        html = f.read()
                    self.send_response(200)
                    self.send_header("Content-Type", "text/html; charset=utf-8")
                    self.send_header("Content-Length", str(len(html)))
                    self.send_header("Cache-Control", "no-cache")
                    self.end_headers()
                    self.wfile.write(html)
                except FileNotFoundError:
                    self._send_json(404, {"error": "not_found", "message": "index.html not found"})
                return

            if path == "/api/v1/config":
                self._send_json(200, CONFIG)
            elif path == "/api/v1/state":
                self._send_json(200, sim.get_state())
            elif path == "/api/v1/events":
                try:
                    since = int(qs.get("since", ["0"])[0])
                except ValueError:
                    since = 0
                self._send_json(200, sim.get_events(since))
            elif path == "/api/v1/diag":
                self._send_json(200, sim.get_diag())
            else:
                self._send_json(404, {"error": "not_found", "message": f"Unknown endpoint {path}"})

        def do_POST(self):
            parsed = urlparse(self.path)
            path = parsed.path

            if path.startswith("/api/v1/"):
                if not self._check_pin():
                    return

            body = self._read_json()
            if body is None:
                self._send_json(400, {"error": "bad_request", "message": "Invalid JSON body"})
                return

            if path == "/api/v1/arm":
                code, res = sim.cmd_arm()
            elif path == "/api/v1/disarm":
                code, res = sim.cmd_disarm()
            elif path == "/api/v1/mute":
                code, res = sim.cmd_mute()
            elif path == "/api/v1/ack":
                code, res = sim.cmd_ack()
            elif path == "/api/v1/siren/test":
                code, res = sim.cmd_siren_test()
            elif path.startswith("/api/v1/beams/"):
                beam_id = path.rsplit("/", 1)[-1].upper()
                if "enabled" not in body or not isinstance(body["enabled"], bool):
                    code, res = 400, {"error": "bad_request", "message": "Body must include boolean 'enabled'"}
                else:
                    code, res = sim.cmd_beam_toggle(beam_id, body["enabled"])
            elif path == "/api/v1/align":
                try:
                    nid = int(body.get("node", 0))
                    on = bool(body.get("on", False))
                    code, res = sim.cmd_align(nid, on)
                except (TypeError, ValueError):
                    code, res = 400, {"error": "bad_request", "message": "Invalid 'node' or 'on'"}
            elif path == "/api/v1/calibrate":
                try:
                    nid = int(body.get("node", 0))
                    step = str(body.get("step", ""))
                    code, res = sim.cmd_calibrate(nid, step)
                except (TypeError, ValueError):
                    code, res = 400, {"error": "bad_request", "message": "Invalid 'node' or 'step'"}
            elif path == "/api/v1/time":
                try:
                    epoch_ms = int(body["epochMs"])
                    code, res = sim.cmd_time(epoch_ms)
                except (KeyError, TypeError, ValueError):
                    code, res = 400, {"error": "bad_request", "message": "Body must include integer 'epochMs'"}
            elif path == "/_sim/trip":
                code, res = sim.sim_trip(str(body.get("beam", "")).upper(), bool(body.get("tripped", True)))
            elif path == "/_sim/offline":
                code, res = sim.sim_offline(int(body.get("node", 0)), bool(body.get("offline", True)))
            elif path == "/_sim/cal_fail":
                code, res = sim.sim_cal_fail(int(body.get("node", 0)), bool(body.get("fail", True)))
            elif path == "/_sim/adc":
                code, res = sim.sim_adc(int(body.get("node", 0)), int(body.get("adc", 780)))
            elif path == "/_sim/reset":
                sim.reset()
                code, res = 200, {"ok": True, "reset": True}
            else:
                code, res = 404, {"error": "not_found", "message": f"Unknown endpoint {path}"}

            self._send_json(code, res)

        def do_DELETE(self):
            parsed = urlparse(self.path)
            path = parsed.path
            if path.startswith("/api/v1/"):
                if not self._check_pin():
                    return
            if path == "/api/v1/events":
                code, res = sim.cmd_clear_events()
            else:
                code, res = 404, {"error": "not_found", "message": f"Unknown endpoint {path}"}
            self._send_json(code, res)

    return FarmGuardHandler


def tty_loop(sim: MasterSim, server: ThreadingHTTPServer):
    print("\nInteractive Simulator Commands:")
    print("  trip B1..B4     - toggle simulated beam trip")
    print("  off 1..4        - toggle simulated node offline")
    print("  fail 1..4       - toggle calibration contrast-fail on node")
    print("  reset           - reset state")
    print("  quit            - stop server\n")
    while True:
        try:
            line = input("sim> ").strip()
        except EOFError:
            break
        if not line:
            continue
        parts = line.split()
        cmd = parts[0].lower()
        if cmd in ("q", "quit", "exit"):
            server.shutdown()
            break
        elif cmd == "trip" and len(parts) == 2:
            bid = parts[1].upper()
            if bid in BEAM_BY_ID:
                nid = BEAM_BY_ID[bid]["sensedBy"]
                tripped = sim.nodes[nid]["base_adc"] >= sim.nodes[nid]["trip"]
                print(sim.sim_trip(bid, tripped))
        elif cmd == "off" and len(parts) == 2:
            nid = int(parts[1])
            if nid in sim.nodes:
                print(sim.sim_offline(nid, not sim.nodes[nid]["sim_offline"]))
        elif cmd == "fail" and len(parts) == 2:
            nid = int(parts[1])
            print(sim.sim_cal_fail(nid, nid not in sim.cal_fail_nodes))
        elif cmd == "reset":
            sim.reset()
            print("Reset complete")
        else:
            print("Unknown command")


def main():
    parser = argparse.ArgumentParser(description="FarmGuard Mock Master Server")
    parser.add_argument("--host", default="127.0.0.1", help="Bind address (default 127.0.0.1)")
    parser.add_argument("--port", type=int, default=8080, help="Bind port (default 8080)")
    parser.add_argument("--pin", default=os.environ.get("FG_PIN", "1234"), help="Operator PIN (default 1234)")
    args = parser.parse_args()

    sim = MasterSim(pin=args.pin)
    ThreadingHTTPServer.allow_reuse_address = True
    server = ThreadingHTTPServer((args.host, args.port), make_handler(sim))
    print(f"FarmGuard Mock Master running at http://{args.host}:{args.port} (PIN: {args.pin})")

    if sys.stdin.isatty():
        t = threading.Thread(target=tty_loop, args=(sim, server), daemon=True)
        t.start()

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down...")
        server.shutdown()


if __name__ == "__main__":
    main()
