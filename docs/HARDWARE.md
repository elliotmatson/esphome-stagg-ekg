# Hardware

> [!WARNING]
> There is mains voltage inside the base. Unplug it before you open it, and leave it unplugged until it's closed. If you aren't comfortable working inside of something that plugs into the wall, don't do this.

## Parts
- A Stagg EKG with a `CON4 bluetooth` connector on the display board
- An ESP32-S3 SuperMini. Other ESP32s should work if they fit and can be powered from 5V.
- 4 wires with female DuPont ends on one side
- A 5V to 3.3V level shifter (recommended, see [below](#do-i-need-a-level-shifter))

## 1. Flash the ESP32
Do this before you connect it to the kettle, and make sure it shows up on your Wi-Fi. After this, only use OTA updates. **Never plug in USB while the base is plugged into the wall.**

## 2. Find CON4
It's the black 4-pin connector on the display board:

![The display board with CON4 outlined](images/board-con4.jpg)

Go by the labels on your own board, not just this photo. Swapping 5V and GND can kill the ESP32.

## 3. Wire it up
| CON4 | ESP32 |
|---|---|
| `+5V` | `5V` |
| `GND` | `GND` |
| `TXD` | GPIO4 |
| `RXD` | GPIO5 |

![Wiring diagram](images/wiring.svg)

I soldered the wires to the ESP32, and used the DuPont ends on CON4. There are a lot of different SuperMini boards, so check the labels on yours.

### Do I need a level shifter?
Probably. The ESP32-S3 isn't rated for 5V on its pins. I connected mine directly and it's been fine so far, but that's a risk I'm ok with. A level shifter on `TXD` and `RXD` is the safer option.

## 4. Close it up
Wrap the ESP32 in heat shrink or Kapton tape so it can't short on anything, and keep it and the wires away from the mains side and the screw holes. Then plug the base in, and the `Link` sensor should turn on in Home Assistant.

## Bluetooth menu
With something connected to CON4, the kettle thinks it's an EKG+. If you hold the dial while the kettle is **off** the base, you'll get a Bluetooth menu. Leave it on "Bluetooth enabled", I haven't tested what happens if you disable it. Holding the dial with the kettle **on** the base still starts the stopwatch.
