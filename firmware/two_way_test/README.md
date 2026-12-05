# Two-Way Framed Bench Test (1 Master + 1 Slave)

This folder tests bidirectional framed communication between **one Master (ESP8266)** and **one Slave (Arduino Nano or Arduino Micro)** over XBee S2C (`9600 baud`).

## Architecture & Turn-Taking

* **Master leads (`master_esp8266_framed`):** Transmits `<REQ:<id>,LDR:<adc>>` every `2500 ms` and waits up to `1500 ms` for the Slave's `<ACK:<id>,LDR:<adc>>`.
* **Slave listens first (`slave_nano_framed` / `slave_micro_framed`):** Stays quiet until a complete `<...>` frame arrives from the Master, then samples its own LDR and transmits `<ACK:<id>,LDR:<adc>>`.
* **Why Master initiates:** Keeping the Slave strictly reactive prevents half-duplex RF/UART collisions when both nodes would otherwise transmit at the same time.

## Sketchesx

| Sketch | Target Board | XBee UART Pins |
| :--- | :--- | :--- |
| `master_esp8266_framed/master_esp8266_framed.ino` | ESP8266 (NodeMCU / D1 Mini) | `SoftwareSerial`: RX = `D2` (`GPIO4`), TX = `D1` (`GPIO5`) |
| `slave_nano_framed/slave_nano_framed.ino` | Arduino Nano / Uno | `SoftwareSerial`: RX = `D2`, TX = `D3` |
| `slave_micro_framed/slave_micro_framed.ino` | Arduino Micro (`ATmega32U4`) | `Serial1` (default): RX = `Pin 0`, TX = `Pin 1` (or `SoftwareSerial(8, 3)` if `USE_HARDWARE_SERIAL1 == 0`) |

> **Note for Arduino Micro:** Never use `D2` for `SoftwareSerial` RX on `ATmega32U4` — it lacks `PCINT` support and will never receive incoming frames.

## Required XBee S2C Settings (XCTU)

| Parameter | Master (Coordinator) | Slave (Router) | Notes |
| :--- | :--- | :--- | :--- |
| Firmware Role | Zigbee Coordinator AT | Zigbee Router AT | Both must be in AT (Transparent) mode (`AP = 0`) |
| `ID` (PAN ID) | `3344` | `3344` | Must match on both modules |
| `BD` (Baud Rate) | `3` (`9600`) | `3` (`9600`) | Matches `xbee.begin(9600)` |
| `DH` / `DL` | `0` / `FFFF` (or Slave `SH`/`SL`) | `0` / `0` (Coordinator) | **Critical:** Coordinator `DL=0` sends to itself, not the Slave |

## Electrical Checklist

1. **Power regulated XBee adapters from `5V / VIN`** (not the MCU's `3V3` pin) to avoid brownouts during TX bursts.
2. **ESP8266 `A0` max is 3.3V:** Power the Master's LDR divider strictly from `3V3`.
3. **Arduino `5V` TX → `3.3V` XBee RX:** Use a `1 kΩ / 2 kΩ` voltage divider if your XBee breakout has no onboard level shifter.
4. **Power `650 nm` lasers from `5V / VIN`**, never from `3V3` or GPIO pins.

## Expected Serial Monitor Output

**Master (`115200` baud):**
```text
[TX] <REQ:0,LDR:484>
[RX] <ACK:0,LDR:712> (RTT: 64 ms)
```

**Slave (`9600` baud):**
```text
[RX] <REQ:0,LDR:484>
[TX] <ACK:0,LDR:712>
```
