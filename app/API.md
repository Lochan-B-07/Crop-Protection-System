# FarmGuard Master REST API v1

Base URL: `http://192.168.4.1` (Master AP) or `http://localhost:8080` (mock server).  
Transport: Standard HTTP/1.1 (`ESP8266WebServer`), polling `GET /api/v1/state` every `500 ms` (no WebSockets).

## Authentication & Errors
- **PIN Header:** Every `POST` and `DELETE` endpoint under `/api/v1/*` requires `X-FG-PIN: <pin>` (default `1234`).
- **401 Unauthorized:** `{"error":"unauthorized","message":"Invalid or missing X-FG-PIN"}`
- **Error Format (4xx/5xx):** `{"error":"<code>","message":"<text>"}`
  - Codes: `unauthorized` (401), `bad_request` (400), `not_found` (404), `conflict` (409).

---

## Read Endpoints (No PIN)

### `GET /`
Returns `200 text/html; charset=utf-8` serving `index.html`.

### `GET /api/v1/config`
Static geometry & metadata used to render the `6.0 m x 3.8 m` perimeter map.
```json
{
  "hardwareRev": "1.0",
  "firmwareVersion": "1.0.0",
  "protocolVersion": 1,
  "arena": {"widthM": 6.0, "depthM": 3.8},
  "sensing": {"defaultTrip": 450, "defaultOk": 550, "minContrast": 150},
  "nodes": [
    {"id": 1, "name": "N1", "role": "master", "board": "NodeMCU v2 (ESP8266)", "senses": "B4", "emitsTo": 2, "x": 0.0, "y": 0.0},
    {"id": 2, "name": "N2", "role": "node",   "board": "Arduino Nano",        "senses": "B1", "emitsTo": 3, "x": 6.0, "y": 0.0},
    {"id": 3, "name": "N3", "role": "node",   "board": "Arduino Nano",        "senses": "B2", "emitsTo": 4, "x": 6.0, "y": 3.8},
    {"id": 4, "name": "N4", "role": "node",   "board": "Arduino Micro",       "senses": "B3", "emitsTo": 1, "x": 0.0, "y": 3.8}
  ],
  "beams": [
    {"id": "B1", "from": 1, "to": 2, "sensedBy": 2},
    {"id": "B2", "from": 2, "to": 3, "sensedBy": 3},
    {"id": "B3", "from": 3, "to": 4, "sensedBy": 4},
    {"id": "B4", "from": 4, "to": 1, "sensedBy": 1}
  ]
}
```

### `GET /api/v1/state`
Polled every `500 ms`.
- `system`: `"DISARMED"` | `"ARMED"` | `"ALARM"`
- `beams[].state`: `"OK"` | `"TRIPPED"` | `"OFFLINE"` | `"BYPASSED"`
- `cal.status`: `"idle"` | `"pending"` | `"aligned_ok"` | `"done"` | `"error"` | `"timeout"`
```json
{
  "seq": 1042,
  "system": "ARMED",
  "siren": false,
  "muted": false,
  "uptimeMs": 912345,
  "epochMs": 1796468000000,
  "alignNode": 0,
  "cal": {"node": 0, "step": "idle", "status": "idle", "message": "", "alignedAvg": 0, "blockedAvg": 0, "trip": 0, "ok": 0},
  "nodes": [
    {"id": 1, "online": true, "ageMs": 20,   "adc": 810, "trip": 450, "ok": 550},
    {"id": 2, "online": true, "ageMs": 1200, "adc": 782, "trip": 450, "ok": 550},
    {"id": 3, "online": true, "ageMs": 950,  "adc": 795, "trip": 450, "ok": 550},
    {"id": 4, "online": true, "ageMs": 1400, "adc": 768, "trip": 450, "ok": 550}
  ],
  "beams": [
    {"id": "B1", "state": "OK", "enabled": true, "obstructed": false},
    {"id": "B2", "state": "OK", "enabled": true, "obstructed": false},
    {"id": "B3", "state": "OK", "enabled": true, "obstructed": false},
    {"id": "B4", "state": "OK", "enabled": true, "obstructed": false}
  ],
  "counts": {"intrusions": 0, "offlineNodes": 0, "bypassedBeams": 0},
  "recentEvents": [
    {"id": 12, "tsMs": 1796467990000, "uptimeMs": 902345, "type": "ARMED", "beam": "", "node": 1, "durationMs": 0, "detail": "System armed"}
  ]
}
```

### `GET /api/v1/events?since=ID`
Returns events with `id > since` sorted ascending by `id` (max 200 retained). Omit `since` (or `since=0`) for full log.
```json
{
  "latestId": 12,
  "total": 12,
  "events": [
    {"id": 12, "tsMs": 1796467990000, "uptimeMs": 902345, "type": "INTRUSION", "beam": "B2", "node": 3, "durationMs": 1850, "detail": "Beam B2 tripped"}
  ]
}
```
Event `type` values: `BOOT`, `ARMED`, `DISARMED`, `INTRUSION`, `RESTORED`, `MUTED`, `ACK`, `NODE_OFFLINE`, `NODE_ONLINE`, `BYPASS`, `CALIBRATED`, `SIREN_TEST`.

### `GET /api/v1/diag`
```json
{
  "firmwareVersion": "1.0.0",
  "hardwareRev": "1.0",
  "protocolVersion": 1,
  "uptimeMs": 912345,
  "freeHeap": 28416,
  "minFreeHeap": 24120,
  "heapFragPct": 8,
  "resetReason": "Power On",
  "crcErrors": 0,
  "rxPackets": 1840,
  "txPackets": 12,
  "dedupDrops": 36,
  "unknownFrames": 0,
  "sirenActive": false,
  "wifiClients": 1
}
```

---

## Control Endpoints (Require `X-FG-PIN`)

| Method | Path | Request Body | Response (`200 OK`) | Notes |
|---|---|---|---|---|
| `POST` | `/api/v1/arm` | `{}` (optional) | `{"ok":true,"system":"ARMED"}` | Flags already-broken beams `obstructed:true` |
| `POST` | `/api/v1/disarm` | `{}` (optional) | `{"ok":true,"system":"DISARMED"}` | Turns siren off, clears mute |
| `POST` | `/api/v1/mute` | `{}` (optional) | `{"ok":true,"muted":true}` | Valid in `ALARM`; siren off, alarm stays active |
| `POST` | `/api/v1/ack` | `{}` (optional) | `{"ok":true,"system":"ARMED"}` | Returns `409` if any enabled beam is `TRIPPED` |
| `POST` | `/api/v1/siren/test` | `{}` (optional) | `{"ok":true,"durationMs":1000}` | Triggers 1 s siren burst |
| `POST` | `/api/v1/beams/{id}` | `{"enabled":false}` | `{"ok":true,"id":"B1","enabled":false}` | `id` in `B1..B4`; `404` if unknown |
| `POST` | `/api/v1/align` | `{"node":2,"on":true}` | `{"ok":true,"alignNode":2}` | `on:false` sets `alignNode:0`; auto-off after 120 s |
| `POST` | `/api/v1/calibrate` | `{"node":2,"step":"aligned"}` | `{"ok":true,"node":2,"step":"aligned","status":"pending"}` | `step` is `"aligned"` or `"blocked"`; `409` if contrast `< 150` or blocked before aligned |
| `POST` | `/api/v1/time` | `{"epochMs":1796468000000}` | `{"ok":true,"epochMs":1796468000000}` | Syncs Master wall-clock offset |
| `DELETE` | `/api/v1/events` | — | `{"ok":true,"cleared":true}` | Clears event ring buffer |
