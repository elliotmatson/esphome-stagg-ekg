# Hardware

> [!WARNING]
> The base contains mains voltage. **Unplug it from the wall before you open it**,
> and leave it unplugged until it is closed again. If you aren't comfortable
> working inside a mains appliance, don't do this.

## What you need

- A Fellow Stagg EKG with a `CON4 bluetooth` connector on its display board
- An ESP32-S3 SuperMini. Other ESP32 boards should work if they fit, take 5 V,
  and have two free GPIOs
- Four short wires with **female DuPont ends** on one side
- A soldering iron for the ESP32 end
- Recommended: a small 5 V to 3.3 V level shifter

## 1. Flash the ESP32 first

Edit [`example.yaml`](../example.yaml), flash the board over USB **before** it goes
anywhere near the kettle, and check that it joins your Wi-Fi. From then on, update
it over Wi-Fi only.

Never connect USB while the base is plugged into the wall. The kettle's 5 V supply
and your computer would be joined through the ESP32.

## 2. Find CON4

With the base unplugged and open, look for the green display board. This one is
`MY-EKG-100 Display Panel V1.1`. CON4 is the black 4-pin connector:

![The display board with CON4 outlined](images/board-con4.jpg)

Its pins are labelled `+5V`, `GND`, `TXD` and `RXD`. **Go by the labels on your
own board**, not only by this photo: swapping 5V and GND can destroy the ESP32.

## 3. Wire it

![Wiring diagram](images/wiring.svg)

| Kettle CON4 | SuperMini | |
|---|---|---|
| `+5V` | `5V` | Powers the ESP32 |
| `GND` | `GND` | |
| `TXD` | `4` (GPIO4) | The kettle sends, the ESP32 listens |
| `RXD` | `5` (GPIO5) | The ESP32 sends, the kettle listens |

Solder the wires to the SuperMini's pads and push the female DuPont ends onto
CON4's pins. SuperMini boards come from many makers, so check the printed labels
on yours too.

### About the level shifter

The ESP32-S3 is a 3.3 V part and isn't specified for 5 V on its pins. The kettle
this was built on is wired **directly, without a level shifter**, and has worked so
far. That is a risk its owner accepted, not a recommendation. A bidirectional
5 V to 3.3 V level shifter on `TXD` and `RXD` is the safer choice.

`open_drain: true` in the example means that the ESP32 only ever pulls the line
low.

## 4. Close it up

- Insulate the ESP32, for example with heat-shrink or Kapton tape, so that it
  can't touch anything.
- Keep it and its wires away from the mains side, the heating contacts and any
  screw holes.
- Keep the antenna end clear of metal if you can.

Then close the base, plug it in, and look for the device in Home Assistant. The
`Link` sensor turns on once the kettle answers.

## Side effect: Bluetooth menu

With something attached to CON4, the kettle believes that it is an EKG+.
**Holding the dial while the kettle is off its base** now opens the EKG+'s Bluetooth
menu. Holding it with the kettle on its base still starts the brew stopwatch.

Leave that menu on **Bluetooth enabled**. Disabling it hasn't been tested, and
might cut off the ESP32.
