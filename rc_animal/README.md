# RC Animal Subsystem (Wheeled Intruder Model)

Remotely piloted 4WD rover carrying a lightweight animal silhouette sized to break the `6.0 m × 3.8 m` perimeter laser beams during live HuT Labs ICRM Expo demonstrations.

---

## Folder Layout

```text
rc_animal/
├── README.md
└── firmware/
    ├── rc_animal_bt/
    │   └── rc_animal_bt.ino      # Primary expo build: ESP8266 + HC-05 Bluetooth SPP
    └── rc_animal_wifi/
        └── rc_animal_wifi.ino    # Fallback build: ESP8266 Wi-Fi AP (192.168.5.1, Ch 11)
```

---

## Radio Link Decision: Bluetooth (`HC-05`) vs Wi-Fi (`ESP8266 AP`)

All three radios in the booth (`Wi-Fi`, `Bluetooth`, and `XBee 802.15.4`) share the `2.4 GHz` band, so protocol behavior under expo crowding decides reliability:

| Criterion | Bluetooth Classic (`HC-05` + ESP8266) — **Recommended** | Wi-Fi SoftAP (`rc_animal_wifi` on Ch 11) — **Fallback** |
| :--- | :--- | :--- |
| **Interference Resistance** | **High:** Adaptive Frequency Hopping (AFH) across `79 × 1 MHz` channels (`1600 hops/s`) hops around crowded booth Wi-Fi and XBee Channel `C` (`2410 MHz`). | **Medium:** Fixed `20 MHz` channel (set to **Channel 11** to avoid XBee Ch `C` & Master Ch `1`, still shares air with venue Wi-Fi). |
| **Latency** | **~10–25 ms** steady serial stream (no TCP handshake/HTTP overhead). | **~10–40 ms** ideal, but can spike `300–800 ms` under Wi-Fi congestion. |
| **Phone Compatibility** | **Android / Laptop:** Works directly with standard *Bluetooth RC Car* apps without disconnecting mobile internet. (**Not supported on iOS** — iOS requires BLE or Wi-Fi.) | **Any browser (Android / iOS / Laptop):** Requires disabling mobile data / keeping "no-internet Wi-Fi" active on phones. |
| **Extra Hardware** | Requires `1× HC-05` module (`~₹200–₹300`). | None (uses ESP8266 onboard Wi-Fi). |

> **Recommendation:** Use **`rc_animal_bt.ino` with an `HC-05`** if piloting from an Android phone or laptop at the expo. Use **`rc_animal_wifi.ino` (Channel 11, `192.168.5.1`)** if piloting from an iPhone or before the `HC-05` arrives.

---

## Hardware Inventory & Power Architecture

* **Available:** `1×` ESP8266 NodeMCU, `1×` L298N dual H-bridge driver, `4×` yellow TT DC gear motors + wheels.
* **Required Power:** **`2× 3.7V` Li-ion cells in series (`2S = 7.4V–8.4V`)** + inline power switch.
  * *Why not `1× 3.7V`?* The L298N drops `~1.8–2.5V` across its H-bridge and its onboard `78M05` `5V` regulator needs `≥ 7V` input — a single `3.7V` cell cannot turn on L298N logic or spin 4 motors under load.
  * *Battery-only ESP8266 power (no buck converter):* Keep `5V_EN` jumper **installed** on the L298N and wire `L298N 5V → ESP VIN` and `L298N GND → ESP GND`. Place a `470–1000 µF` capacitor across `VIN`–`GND` if motor reversals reset the ESP8266, and **always turn off battery power before plugging USB into the ESP8266**.

---

## Wiring Pinout (Common to Both Firmwares)

**Before wiring L298N:** Remove the black jumpers on **`ENA`** and **`ENB`** so PWM speed control works.

| ESP8266 NodeMCU | Connects To | Function |
| :--- | :--- | :--- |
| `D1` (`GPIO5`) | `L298N ENA` | Left motors PWM |
| `D5` (`GPIO14`) | `L298N IN1` | Left forward (`LF`) |
| `D6` (`GPIO12`) | `L298N IN2` | Left reverse (`LB`) |
| `D2` (`GPIO4`) | `L298N ENB` | Right motors PWM |
| `D7` (`GPIO13`) | `L298N IN3` | Right forward (`RF`) |
| `D0` (`GPIO16`) | `L298N IN4` | Right reverse (`RB`) |
| `GND` | `L298N GND` | Common ground |
| `VIN` | `L298N 5V` *(optional if USB powered)* | ESP8266 5V rail (`2S` battery only) |

* **Motors:** Wire the 2 left motors in parallel to `OUT1`/`OUT2` and the 2 right motors in parallel to `OUT3`/`OUT4` (check wheel spin direction before gluing).
* **`HC-05` Bluetooth (`rc_animal_bt.ino` only):**
  * `HC-05 VCC` → `ESP VIN` (`5V`)
  * `HC-05 GND` → `ESP GND`
  * `HC-05 TXD` → `ESP D4` (`GPIO2`, `SoftwareSerial RX`)
  * `HC-05 RXD` → `ESP D3` (`GPIO0`, `SoftwareSerial TX`)

---

## Mechanical & Expo Perimeter Requirements

1. **Height Matching Laser Beam:** Mount the lightweight animal silhouette (coroplast / foamboard / cardboard) so its solid torso/back extends **`≥ 10 cm` above the perimeter laser beam height** on the `1.3 m` corner posts.
2. **Minimum Body Width for `150 ms` Debounce:** The Crop Protection firmware requires **`150 ms`** of continuous beam break to trigger (`THRESHOLD_TRIP = 450`). Ensure the animal body panel at beam height is **at least `20–25 cm` long** (avoid thin sticks or legs with gaps) so even a full-speed crossing (`~0.6 m/s`) blocks the beam for `> 300 ms`.
3. **Soil Bed Traction & Weight:** Keep total upper body mass under `~300 g` with a low center of gravity. Use wide high-grip tires (or compact a crossing strip across the `6.8 m × 4.8 m` soil bed) so the yellow TT motors don't bog down in loose soil.

---

## Serial / HTTP Command Protocol

Both firmwares share the exact same single-character command set:
* **Drive:** `F` (Forward), `B` (Reverse), `L` (Left), `R` (Right), `G` (Fwd-Left), `I` (Fwd-Right), `H` (Rev-Left), `J` (Rev-Right), `S` (Stop)
* **Speed (`PWM`):** `1` (`150`) through `9` (`235`), `q` (`255` max)
