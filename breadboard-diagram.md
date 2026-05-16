# Breadboard-style Wiring (ASCII)

Below is a simplified breadboard-style ASCII wiring guide for your ESP32 speed meter using the parts you showed (ESP32 devkit, 16x2 HD44780 LCD in parallel, two IR obstacle sensor modules, LED, panel-mount pushbutton).

Legend:
- ESP = ESP32 devkit
- LCD = HD44780 16x2 (use D4..D7 for 4-bit mode)
- S1, S2 = IR obstacle modules (VCC, GND, OUT)
- BTN = panel-mount momentary pushbutton
- LED = indicator LED (X1->GPIO via resistor, X2->GND)
- POT = 10k trimmer (VO contrast)

Note: This is schematic/visual; wire names correspond to `circuit-diagram.md` and the sketch `vl1.ino`.

+-------------------------------------------------------------+
| Breadboard view (conceptual)                                |
+-------------------------------------------------------------+
| ESP32 devkit (left)                Breadboard Rails         |
|                                                              |
|  USB
|  o-------------------------------------------+  +-----------+ |
|  |  ESP32 pins (sample)                     |  |  LCD 5V   | |
|  |  3V3 o-----------------------------------|--|VDD        | |
|  |  GND o-----------------------------------+--|GND        | |
|  |  GPIO18 (RS) ----+------------------------->|RS        | |
|  |  GPIO19 (EN) ----+------------------------->|E         | |
|  |  GPIO21 (D4) ----+------------------------->|D4        | |
|  |  GPIO22 (D5) ----+------------------------->|D5        | |
|  |  GPIO23 (D6) ----+------------------------->|D6        | |
|  |  GPIO25 (D7) ----+------------------------->|D7        | |
|  |                                          POT->|VO (wiper)| |
|  |  GPIO27 (S1 OUT) ---> [wire] -----------> S1 OUT       | |
|  |  GPIO26 (S2 OUT) ---> [wire] -----------> S2 OUT       | |
|  |  GPIO32 --/resistor(220R)--> [LED X1] --> X2 -> GND    | |
|  |  GPIO33 --> [BTN leg A]                      BTN leg B->GND |
|  |                                          LCD backlight depends|
|  +-----------------------------------------------------------+ |
+---------------------------------------------------------------+

Wiring table (concise):
- ESP32 3V3 -> S1 VCC, S2 VCC (shared 3V3 rail)
- ESP32 GND -> all GNDs (LCD GND, sensors GND, LED X2, BTN)
- LCD VDD -> LCD 5V rail (ESP32 VIN/5V if available, or external 5V)
- LCD VO -> middle (wiper) of 10k potentiometer (ends to LCD VDD and GND)
- LCD RS -> GPIO18
- LCD RW -> GND
- LCD E  -> GPIO19
- LCD D4 -> GPIO5
- LCD D5 -> GPIO17
- LCD D6 -> GPIO16
- LCD D7 -> GPIO4
- Sensor1 OUT -> GPIO27
- Sensor2 OUT -> GPIO26
- LED X1 -> 220Ω -> GPIO32; LED X2 -> GND
- Pushbutton: one terminal -> GPIO33, other -> GND (uses internal pull-up)

Quick assembly notes:
- If your ESP32 board exposes `5V` or `VIN` pin, use it for `LCD VDD`. If not, use a separate 5V supply and connect its GND to ESP32 GND.
- Set `RW` permanently to GND for write-only usage.
- Use a 10k potentiometer for `VO` contrast adjustment; if unavailable, try a 1k-5k resistor to GND for initial testing (contrast may be off).
- Verify IR sensor modules accept 3.3V on their VCC; many do. If a module requires 5V, power it from 5V but ensure its OUT is safe for 3.3V GPIO (usually ok if open-collector or TTL-level; otherwise use level shifting).

If you want a pictorial PNG, I can produce a breadboard image next (I can output a Fritzing-like layout or an annotated photo). Which do you prefer: `PNG breadboard image` or `detailed ASCII wiring with pin mapping` (more exact pin labels)?
