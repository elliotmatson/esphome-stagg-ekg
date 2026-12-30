# esphome-stagg-ekg

[![CI](https://github.com/elliotmatson/esphome-stagg-ekg/actions/workflows/ci.yml/badge.svg)](https://github.com/elliotmatson/esphome-stagg-ekg/actions/workflows/ci.yml)

An [ESPHome](https://esphome.io) component that adds local control to the **original Fellow Stagg EKG**, the one without Bluetooth or Wi-Fi.

The display board in the base has an unused 4-pin connector labelled `CON4 bluetooth`, with 5V, ground, and a serial port. If you connect an ESP32 to it, you can read everything the kettle knows, set the temperature, and turn it on and off from Home Assistant. The dial and switches on the kettle still work like normal.

![Wiring diagram: CON4 +5V to 5V, GND to GND, TXD to GPIO4, RXD to GPIO5](docs/images/wiring.svg)

> [!WARNING]
> - **There is mains voltage inside the base.** Unplug it before you open it.
> - **Never plug USB into the ESP32 while the base is plugged into the wall.** Flash it first, then use OTA updates.
> - You're turning on a heater remotely, and the kettle doesn't know if it's empty. The [low water shutoff](#low-water-shutoff) is only a backup.

This isn't affiliated with Fellow, and opening your kettle will probably void the warranty.

## Features
- **On/off and target temperature** - shows up as a water heater in Home Assistant
- **Sensors** - water temperature, hold time, brew stopwatch, and if it's on the base
- **Presets** - name your favorite temperatures
- **Water amount** - estimated from how fast it heats up
- **Remembers your temperature** - the kettle goes back to 212°F when it loses power, so this sets it back
- **Won't turn on if it's off the base**

## Compatibility
I've only tested this on my own kettle, which has a `MY-EKG-100 Display Panel V1.1` board. If you have a different version, look for a `CON4` connector with the same labels. If you try it, open an issue and let me know if it worked!

The EKG+ and EKG Pro are different, and I haven't tested either one.

## Installation
1. Edit [`example.yaml`](example.yaml) and flash it to your ESP32. You'll need ESPHome 2026.12 or newer.
2. Wire it to the kettle. See [Hardware](docs/HARDWARE.md).

If you already have a config, these are the parts you need:

```yaml
external_components:
  - source: github://elliotmatson/esphome-stagg-ekg
    components: [stagg_ekg]

uart:
  rx_pin: GPIO4         # CON4 TXD
  tx_pin:               # CON4 RXD
    number: GPIO5
    mode:
      output: true
      open_drain: true
  baud_rate: 9600

stagg_ekg:

water_heater:
  - platform: stagg_ekg
    name: Kettle
    unit_of_measurement: °F   # default is °C
```

## Configuration
[`example.yaml`](example.yaml) has all of the sensors in it, just remove the ones you don't want. Here are the ones that need some explaining:

| Sensor | Meaning |
|---|---|
| `hold_remaining` | Time left keeping the water hot, 60 minutes with the hold switch on or 5 with it off. The kettle starts this over every time you lift it. |
| `stopwatch` | The kettle's brew timer. |
| `water_amount`, `fill_level` | Estimated water in grams, and as a percent of 900g. See [Water amount](#water-amount). |
| `low_water` | The low water shutoff turned the kettle off. Lift the kettle to clear it. |
| `link` | The kettle is responding. |

`hold_remaining` and `stopwatch` are also available as a `text_sensor`, which shows them like `5:44` instead of seconds.

While the kettle is on, Home Assistant shows it as "Electric". Water heaters don't have a plain "On" state, so that was the closest option.

### Presets
```yaml
select:
  - platform: stagg_ekg
    name: Preset
    presets:
      Tea: 185 °F
      Coffee: 198 °F
      Boiling: 212 °F
```
These only change the temperature, they don't turn the kettle on. It shows `Custom` for any other temperature.

### Power switch
```yaml
switch:
  - platform: stagg_ekg
    power:
      name: Power
```
This is optional, since the water heater can already turn the kettle on and off. It's useful if you want a normal toggle, but keep in mind that anything that turns on a group of switches can also turn on your kettle.

### Low water shutoff
```yaml
stagg_ekg:
  low_water_shutoff:
    rise_limit: 3 °F/s   # default, can also be °C/s
```
A nearly empty kettle heats up really fast, so this turns it off if the temperature rises faster than the limit. It won't turn back on until you lift the kettle. It's off by default.

Mine peaked at 1.4°F/s with 500g of water, 2.4°F/s with 300g, and 4.4 to 5°F/s when it was almost empty.

> [!CAUTION]
> Don't rely on this to protect an empty kettle. The temperature reading is about 20 seconds behind the heater, and I haven't tested it completely dry.

### Water amount
There's no scale in the kettle, so this is based on how fast the water heats up. The heater always runs at about the same power, so twice the water takes twice as long to heat:

```
grams = 470 / (°F per second) + 6
```

The 470 is how much heat the water gets, which works out to about 1100W. The 6 is a small correction to fit my measurements. I used 300g and 900g to get those numbers, then checked them with 500g:

| Water | Heating rate | Estimate |
| --- | --- | --- |
| 300g | 1.60°F/s | 300g |
| 500g | 0.94°F/s | 510g |
| 900g | 0.526°F/s | 900g |

Each time the kettle heats up:
1. It ignores the first 25°F, since the temperature reading is about 20 seconds behind the heater.
2. It fits a straight line through the readings after that, and the slope is the heating rate. A line works better than comparing two readings, since the kettle only reports whole degrees.
3. After another 25°F, it shows the first estimate, and keeps updating it as the water heats.
4. It stops 12°F below the target, since the kettle starts to ease off there. The last estimate stays while the water is hot.

The estimate is rounded to 10g and stops at 900g, which is about the fill line. `fill_level` is the same number as a percent of 900g.

Since it needs 50°F of heating before it gets close to the target, it works best when you start with cool water. For a 198°F target, the water needs to start below about 135°F. It shows unknown if:
- It hasn't heated enough yet, or the water was already hot
- The readings don't fit a straight line, or the answer doesn't make sense
- You lifted the kettle, since you probably poured some out
- The temperature dropped 4°F or more within 15 seconds, since you probably added water
- It's off and cooled below 100°F, since adding more water wouldn't be noticeable

#### Calibration
The defaults are from my kettle on 120V, so you may need to calibrate yours, especially if your voltage is different. Heat two different amounts of cool water, find how fast each one heated in °F per second (skip the first 30°F and the last 15°F), and then set:
```yaml
stagg_ekg:
  fill_calibration:
    heat: 470     # (grams2 - grams1) / (1/rate2 - 1/rate1)
    offset: 6     # grams1 - heat/rate1
```

### Other options
Set `restore_target: false` under `stagg_ekg` if you don't want it to set your temperature back after the kettle loses power.

## More
- [Hardware](docs/HARDWARE.md) - parts, wiring, and putting it back together
- [Home Assistant](docs/HOME_ASSISTANT.md) - automations for an iOS Live Activity, and for asking if you want the kettle on in the morning
- [Protocol](docs/PROTOCOL.md) - how the kettle talks, if you want to build something else with it

## Thanks
[tlyakhov/fellow-stagg-ekg-plus](https://github.com/tlyakhov/fellow-stagg-ekg-plus) and [levi/stagg-ekg-plus-ha](https://github.com/levi/stagg-ekg-plus-ha) figured out the EKG+ Bluetooth protocol. This kettle uses the same message numbers, which made it a lot easier to work out.
