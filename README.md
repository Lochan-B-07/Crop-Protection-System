# Crop Protection System (ICROM)

An automated perimeter intrusion detection and deterrence prototype built to detect and deter stray and wild animals from entering agricultural plots, paired with a remotely controlled animal target for live ICROM demonstrations.

Adapted from *Design and Implementation of Junction Boxes for Preventing Animal Attacks in Farms* (Megalingam et al., IEEE SCEECS 2020 — see [`docs/Design_and_Implementation_of_Junction_Boxes_for_Preventing_Animal_Attacks_in_Farms.md`](docs/Design_and_Implementation_of_Junction_Boxes_for_Preventing_Animal_Attacks_in_Farms.md)), replacing GSM/SMS alerts with an **ESP8266 Master** hosting a local offline Wi-Fi dashboard (`http://192.168.4.1`) and driving an isolated siren/buzzer.

---

## System Overview

* **Detection:** 4-corner closed-loop optical laser–LDR tripwire perimeter (`B1`–`B4`). Each corner reads its local LDR (`A0`) through a voltage divider and projects a `650 nm` laser beam to the next corner.
* **Wireless Telemetry:** Corner slave nodes transmit framed Zigbee UART packets (`9600` baud, `<NODE<id>:T|O,ADC:...,SEQ:...>`) with `3×` non-blocking transition repeats and staggered heartbeats (`2.1 s`, `2.6 s`, `3.1 s`) to the Master coordinator.
* **Signal Conditioning & Calibration:** Hysteresis (`DEFAULT_TRIP = 450`, `DEFAULT_OK = 550`, `MIN_CONTRAST = 150`), `150 ms` non-blocking debounce, black light-shielding tubes over LDRs, and EEPROM-persisted per-node calibration via the web UI.
* **Deterrence & Monitoring:** On an armed perimeter breach, the Master triggers the siren output (`D5`, `3–30 s` window) and updates the embedded offline web dashboard (`app/index.html` served from `firmware/farmguard_master/index_html_gz.h` over `/api/v1/*`).
* **Demo Intruder Subsystem:** 4WD TT-motor rover (`rc_animal/`) carrying the animal target, controlled over Bluetooth SPP (`HC-05`, recommended) or fallback Wi-Fi SoftAP (`Ch 11`).

---

## Field Setup & Test Area

* **Plot Dimensions:** `24 × 29 ft` (`~696 sq ft` / `~106 ft` outer perimeter)
* **Demo Target:** `2 ft` double-sided animal model for multi-angle visibility and sensor calibration
* **Planned Layout & Guide:** See [`docs/field_setup_plan_24x29ft.pdf`](docs/field_setup_plan_24x29ft.pdf) and [`docs/images/field_setup_24x29ft.png`](docs/images/field_setup_24x29ft.png) for a `1 ft` inset (`22 × 27 ft`) corner layout.
* **On-Site Verification (*TBD / update as verified*):** Exact corner post height, beam elevation for the `2 ft` target, outdoor sunlight LDR thresholds, and final battery pack configuration are to be verified on-site during deployment. *(Note: `docs/images/expo_arena_layout.png` and `docs/images/rc_animal_chassis_2ft6in.png` archive an earlier `6.0 m × 3.8 m` indoor layout and `2 ft 6 in` rover blueprint.)*

---

## Repository Structure

```text
Crop-Protection-System/
├── app/
│   ├── API.md                               # REST API v1 contract (500 ms polling)
│   ├── index.html                           # Self-contained offline FarmGuard web dashboard
│   └── mock_server.py                       # Python 3 stdlib Master simulator (port 8080)
├── docs/
│   ├── Design_and_Implementation_of_Junction_Boxes_for_Preventing_Animal_Attacks_in_Farms.md
│   ├── field_setup_plan_24x29ft.pdf         # 24 × 29 ft outdoor field setup plan
│   └── images/
│       ├── expo_arena_layout.png            # Earlier 6.0 m × 3.8 m arena reference
│       ├── field_setup_24x29ft.png          # 24 × 29 ft field layout & post elevation
│       └── rc_animal_chassis_2ft6in.png     # Earlier 2 ft 6 in rover chassis blueprint
├── firmware/
│   ├── farmguard_master/
│   │   ├── farmguard_master.ino             # Node 4 Master (ESP8266, 192.168.4.1)
│   │   └── index_html_gz.h                  # Gzipped web UI embedded in Master flash
│   ├── farmguard_slave_nano/
│   │   └── farmguard_slave_nano.ino         # Node 1 or Node 2 Slave (Arduino Nano)
│   ├── farmguard_slave_micro/
│   │   └── farmguard_slave_micro.ino        # Node 3 Slave (Arduino Micro, 1-way D3 TX)
│   └── tests/                               # Earlier XBee & two-way bench-test sketches
│       ├── master_esp8266_zigbee_test_b/
│       ├── SLAVE/
│       └── two_way_test/
├── rc_animal/
│   ├── README.md                            # RC animal wiring, radio choice & commands
│   └── firmware/
│       ├── rc_animal_bt/rc_animal_bt.ino      # ESP8266 + HC-05 Bluetooth SPP (primary)
│       ├── rc_animal_drive/rc_animal_drive.ino# ESP8266 Wi-Fi AP car-style drive UI (Ch 11)
│       └── rc_animal_wifi/rc_animal_wifi.ino  # ESP8266 Wi-Fi AP Ch 11 (192.168.5.1)
├── .gitignore
└── README.md
```

---

## Hardware & Firmware Mapping

Firmware node roles and pinouts from `firmware/farmguard_master/farmguard_master.ino`, `firmware/farmguard_slave_nano/farmguard_slave_nano.ino`, and `firmware/farmguard_slave_micro/farmguard_slave_micro.ino`:

| Node | Role | Board | XBee UART (`9600` baud) | Senses / Emits |
| :--- | :--- | :--- | :--- | :--- |
| **Node 1** | Slave 1 | Arduino Nano | `SoftwareSerial(2, 3)` (`D2` RX / `D3` TX) | Senses `B4` (`A0` + `10 kΩ` divider), laser → Node 2 (`2.1 s` heartbeat) |
| **Node 2** | Slave 2 | Arduino Nano | `SoftwareSerial(2, 3)` (`D2` RX / `D3` TX) | Senses `B1` (`A0` + `10 kΩ` divider), laser → Node 3 (`2.6 s` heartbeat) |
| **Node 3** | Slave 3 | Arduino Micro | `SoftwareSerial(2, 3)` (1-way TX on `D3`) | Senses `B2` (`A0` + `10 kΩ` divider), laser → Node 4 (`3.1 s` heartbeat) |
| **Node 4** | Master | ESP8266 (NodeMCU v2) | `SoftwareSerial(D2, D1)` (`D2` RX / `D1` TX) | Senses `B3` (`A0` on `3.3V` divider), laser → Node 1, siren on `D5` |

> **Electrical Constraints:**
> 1. Power Node 4 (ESP8266) `A0` LDR divider strictly from **`3.3V`** (never `5V`).
> 2. Power `650 nm` lasers from **`5V` / `VIN`** (never `3.3V` or GPIO pins).
> 3. Power regulated XBee adapters from **`5V` / `VIN`**; if using passive `3.3V` breakouts with `5V` Arduinos, use a `1 kΩ / 2 kΩ` divider on TX and external `3.3V` supply (exact radio module revision & PAN ID config in XCTU: *TBD / update as verified*).
> 4. Isolate the siren/buzzer on `D5` via a logic-level MOSFET (`IRLZ44N`) or opto-relay with a `1N4007` flyback diode.

*(Note: `app/mock_server.py` and `app/API.md` use an earlier node numbering where `N1` is Master on a `6.0 m × 3.8 m` arena; firmware uses `Node 4` as Master.)*

---

## Setup / Usage

### 1. Clone the Repository
```bash
git clone https://github.com/Lochan-B-07/Crop-Protection-System.git
cd Crop-Protection-System
git pull origin main
```

### 2. Test the Web Dashboard Without Hardware (Python 3 Mock Server)
Uses Python 3 standard library only (no external packages required):
```bash
python app/mock_server.py --host 127.0.0.1 --port 8080 --pin 1234
```
Open `http://127.0.0.1:8080` in a browser. While running in a terminal, you can simulate events with TTY commands (`trip B1`, `off 2`, `fail 3`, `reset`, `quit`).

### 3. Flash Perimeter Firmware (Arduino IDE)
*Board package versions & exact library versions: TBD / update as verified.*

1. **Slaves (`Node 1` & `Node 2`):** Open `firmware/farmguard_slave_nano/farmguard_slave_nano.ino`, set `const uint8_t NODE_ID = 1;` (or `2`), and upload to each Arduino Nano.
2. **Slave (`Node 3`):** Open `firmware/farmguard_slave_micro/farmguard_slave_micro.ino` and upload to the Arduino Micro.
3. **Master (`Node 4`):** Open `firmware/farmguard_master/farmguard_master.ino` (with `index_html_gz.h` in the same folder) and upload to the ESP8266 NodeMCU.

### 4. Operate the Live System
1. Power **Node 4 (Master)** and **Nodes 1–3**.
2. Connect a phone or laptop to the Master Wi-Fi AP:
   * **SSID:** `FarmGuard_Expo`
   * **Password:** `farmguard123` (Channel `6`)
   * **Dashboard URL:** `http://192.168.4.1`
   * **Operator PIN:** `1234` (sent as `X-FG-PIN` header for `POST` / `DELETE` actions per `app/API.md`)
3. Run per-node alignment/calibration in the dashboard before arming the perimeter.

### 5. RC Animal Setup (Optional Demo Intruder)
See [`rc_animal/README.md`](rc_animal/README.md) for L298N wiring (`D1/D5/D6`, `D2/D7/D0`) and `2S` Li-ion battery power:
* **Primary (Bluetooth):** Flash `rc_animal/firmware/rc_animal_bt/rc_animal_bt.ino` (HC-05 on `D4` RX / `D3` TX, `9600` baud).
* **Car-Style Wi-Fi Drive:** Flash `rc_animal/firmware/rc_animal_drive/rc_animal_drive.ino` (AP `RC_CAR` / `robot1234`, Channel `11`, `http://192.168.5.1`, steering + accelerator + brake web UI).
* **Fallback (Wi-Fi):** Flash `rc_animal/firmware/rc_animal_wifi/rc_animal_wifi.ino` (AP `RC_CAR` / `robot1234`, Channel `11`, `http://192.168.5.1`).

---

## Contributors

* **Lochan B** ([@Lochan-B-07](https://github.com/Lochan-B-07))
* **Varshitha Gedda** ([@varshithaaaagedda](https://github.com/varshithaaaagedda))
