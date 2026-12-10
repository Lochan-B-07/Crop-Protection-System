# Smart Farm Intrusion Detection & Deterrence System

**HuT Labs Expo (ICRM)** — Live automated farm perimeter intrusion detection and deterrence demonstration paired with a mechanised animal model.

Based on *Design and Implementation of Junction Boxes for Preventing Animal Attacks in Farms* (Megalingam et al., IEEE SCEECS 2020 — see [`docs/Design_and_Implementation_of_Junction_Boxes_for_Preventing_Animal_Attacks_in_Farms.md`](docs/Design_and_Implementation_of_Junction_Boxes_for_Preventing_Animal_Attacks_in_Farms.md)), adapted for reliable indoor expo operation by replacing SIM900A GSM/SMS alerting with an **ESP8266 Master** hosting a zero-internet local Wi-Fi dashboard (`192.168.4.1`) and driving a high-decibel siren.

---

## Repository Structure

```text
Crop-Protection-System/
├── app/                                 # Offline FarmGuard web dashboard & mock server
│   ├── API.md                           # REST API v1 contract (polled @ 500 ms)
│   ├── index.html                       # Self-contained offline dashboard (50 KB, embedded in Master)
│   └── mock_server.py                   # Python 3 standard-library simulator
├── docs/
│   └── Design_and_Implementation_of_Junction_Boxes_for_Preventing_Animal_Attacks_in_Farms.md
├── firmware/
│   ├── farmguard_master/                # App-integrated Master (NODE 4 ESP8266, 192.168.4.1)
│   ├── farmguard_slave_nano/            # App-integrated Nano Slave (NODE 1 or NODE 2)
│   ├── farmguard_slave_micro/           # App-integrated Micro Slave (NODE 3, 1-way TX on D3)
│   └── tests/                           # Earlier XBee bench-test sketches
│       ├── master_esp8266_zigbee_test_b/
│       ├── SLAVE/
│       └── two_way_test/
├── rc_animal/                           # Mechanised wheeled animal intruder subsystem
│   ├── firmware/
│   │   ├── rc_animal_bt/                # ESP8266 + HC-05 Bluetooth SPP (expo primary)
│   │   └── rc_animal_wifi/              # ESP8266 Wi-Fi AP Ch 11 (192.168.5.1, fallback)
│   └── README.md
├── .gitignore
└── README.md
```

---

## System Architecture (4-Corner Closed-Loop Perimeter)

Four `1.3 m` sensor posts form a `6.0 m × 3.8 m` optical laser-LDR tripwire perimeter inside a `6.8 m × 4.8 m` raised soil bed. Each corner node monitors its local LDR beam (`A0`) and projects a `650 nm` laser to the next corner, communicating over Zigbee (`9600 baud`, PAN ID `3344`).

| Node | Role | Controller | XBee Link | Responsibilities |
| :--- | :--- | :--- | :--- | :--- |
| **Node 1** | Slave 1 / End Device | Arduino Nano | SoftwareSerial (`D2`/`D3`) | Senses Beam `B4` (`A0`) + Laser → Node 2; transmits `<NODE1:T\|O,ADC:...,SEQ:...>` (3× on transition + `2.1 s` heartbeat). |
| **Node 2** | Slave 2 / End Device | Arduino Nano | SoftwareSerial (`D2`/`D3`) | Senses Beam `B1` (`A0`) + Laser → Node 3; transmits `<NODE2:T\|O,ADC:...,SEQ:...>` (3× on transition + `2.6 s` heartbeat). |
| **Node 3** | Slave 3 / End Device | Arduino Micro | SoftwareSerial TX (`D3`) | Senses Beam `B2` (`A0`) + Laser → Node 4; 1-way TX `<NODE3:T\|O,ADC:...,SEQ:...>` (`3.1 s` heartbeat). |
| **Node 4** | Master / Coordinator | ESP8266 (NodeMCU) | SoftwareSerial (`D2`/`D1`) | Senses Beam `B3` (`A0`) + Laser → Node 1; receives `NODE1–3`; drives siren on `D5` (`3–30 s`); hosts `FarmGuard_Expo` (`192.168.4.1`) & `/api/v1/*`. |

---

## Sensing & Signal Conditioning

* **Voltage Divider:** `VCC → LDR → A0 → Fixed Resistor (10 kΩ / 2.2 kΩ) → GND` (high ADC = laser aligned; low ADC = beam broken).
* **Hysteresis & Debounce:** `THRESHOLD_TRIP = 450`, `THRESHOLD_OK = 550`, `150 ms` non-blocking debounce, and `5000 ms` periodic heartbeat packets to prevent desync.
* **Optical Shielding:** Black light-shielding tubes over LDRs to reject ambient expo hall lighting.

---

## Critical Electrical Constraints

1. **ESP8266 `A0` Limit:** Power Master's (Node 4) LDR voltage divider strictly from **3.3V** (never 5V).
2. **XBee Adapter Power & Logic:** Power regulated XBee adapters (with onboard 3.3V LDO) from **5V / VIN** to avoid dropout. For passive breakouts, use an external 3.3V regulator and a `1 kΩ / 2 kΩ` voltage divider on 5V Arduino TX lines.
3. **Laser Power:** Power `650 nm` lasers from the **5V / VIN** rail — never from 3.3V or GPIO pins.
4. **Siren Isolation:** Never drive the 12V siren/buzzer directly from ESP8266 `D5`/`D7` (`12 mA` GPIO max). Isolate via a logic-level N-MOSFET (`IRLZ44N`) or 3.3V optocoupler relay with a `1N4007` flyback diode and a physical mute switch.

---

## Expo Arena Layout

* **Raised Soil Bed:** `6.8 m × 4.8 m` (`22 ft × 16 ft`), `250 mm` (`10 in`) deep, ~150 potted crop plants.
* **Active Detection Perimeter:** `6.0 m × 3.8 m` with `1.3 m` corner posts.
* **Team Desk:** `1.5 m × 0.6 m` (`5 ft × 2 ft`), `1.0 m` high (live dashboard & visitor interaction).
* **Staff-Only Pilot Station:** `1.8 m × 3.0 m` (`6 ft × 10 ft`), `1.2 m` side walls (mechanised animal control).
* **Auxiliary Area:** Drone landing base and power extension outside the crop protection perimeter.
