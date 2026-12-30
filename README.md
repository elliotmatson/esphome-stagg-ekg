# esphome-stagg-ekg

Local control of the **original Fellow Stagg EKG** kettle (the one without
Bluetooth or Wi-Fi) from [ESPHome](https://esphome.io) and Home Assistant.

The original EKG's display board has an unused 4-pin connector
labelled **CON4 bluetooth**, with 5 V, ground and a serial port. It turns out to
speak a simple protocol. An ESP32 plugged into it can read everything the kettle
knows, set the temperature, and turn it on and off.

![Wiring diagram: CON4 +5V to 5V, GND to GND, TXD to GPIO4, RXD to GPIO5](docs/images/wiring.png)

> [!WARNING]
> - **There is mains voltage inside the base.** Unplug it from the wall before
>   you open it.
> - **Never connect USB to the ESP32 while the base is plugged in.** Flash it
>   first, then update it over Wi-Fi.
> - **The kettle can't measure how much water is in it.** Turning on a heater
>   remotely is your responsibility. See [Low water shutoff](#low-water-shutoff).
> - Opening the kettle ends its warranty. This project isn't affiliated with or
>   endorsed by Fellow.

## Features

- On/off and target temperature, as a Home Assistant water heater
- Water temperature, heating rate, brew stopwatch and time left on hold
- Whether the kettle is on its base, on hold, and at its target
- Named presets
- Won't turn the kettle on while it is off its base
- Puts your target back after a power cut (the kettle itself goes back to 212 °F)
- Optional low water shutoff
- The dial and switches keep working as before

## Compatibility

| Kettle | Works? |
|---|---|
| Stagg EKG, board `MY-EKG-100 Display Panel V1.1` | Yes, this is the one it was built on |
| Stagg EKG, other board versions | Unknown. Check for a `CON4` connector with the same labels |
| Stagg EKG+ (Bluetooth), EKG Pro, Corvo EKG | Not tested |

So far this has been tested on **one kettle**. If yours works, or doesn't,
please open an issue with your board version.

## Hardware

An ESP32-S3 SuperMini, four wires, and about half an hour.
See **[docs/HARDWARE.md](docs/HARDWARE.md)**.

## Installation

[`example.yaml`](example.yaml) is a complete config. The parts that matter:

```yaml
external_components:
  - source: github://elliotmatson/esphome-stagg-ekg
    components: [stagg_ekg]

uart:
  rx_pin: GPIO4            # CON4 TXD
  tx_pin:                  # CON4 RXD
    number: GPIO5
    mode:
      output: true
      open_drain: true
  baud_rate: 9600

stagg_ekg:

water_heater:
  - platform: stagg_ekg
    name: Kettle
    unit_of_measurement: °F
```

Requires ESPHome 2026.12 or newer.

## Configuration

### `stagg_ekg`

| Option | Default | |
|---|---|---|
| `restore_target` | `true` | Set the last target again after the kettle loses power |
| `low_water_shutoff` | off | See [low water shutoff](#low-water-shutoff) |
| `fill_calibration` | 120 V kettle | See [fill level](#fill-level) |
| `uart_id` | | Only needed with more than one UART |

### `water_heater`

`unit_of_measurement` is `°C` (default) or `°F`. The kettle takes whole degrees
in the unit its own C/F switch is set to, from 40 to 100 °C (104 to 212 °F).
While it is on, the state reads `electric`, which is Home Assistant's name for an
electric heater that is running.

### `sensor`

| Key | |
|---|---|
| `water_temperature` | Unknown while the kettle is off its base |
| `heating_rate` | Average over about 5 seconds. `unit_of_measurement`: `°C/s` or `°F/s` |
| `water_amount` | Estimated water in grams. See [fill level](#fill-level) |
| `fill_level` | The same, as a percentage of 900 g |
| `hold_remaining` | Seconds left keeping the water warm, once it reaches the target. 60 minutes with the hold switch on, 5 with it off. Keeps counting while the kettle is lifted, though the kettle starts over once it is back at temperature. Unknown when it isn't counting |
| `stopwatch` | The brew stopwatch, in seconds. Unknown when it isn't running |

### `text_sensor`

| Key | |
|---|---|
| `hold_remaining`, `stopwatch` | The same times written like a clock, such as `5:44`. `Off` when not running |

Give them different names from the sensors, because Home Assistant puts both under `sensor.`.

### `binary_sensor`

| Key | |
|---|---|
| `power` | The kettle is on |
| `hold` | Position of the hold switch |
| `on_base` | The kettle is on its base |
| `target_reached` | The water has reached the target |
| `low_water` | The low water shutoff tripped. Clears when the kettle is lifted |
| `link` | The kettle is answering |

### `select`

```yaml
select:
  - platform: stagg_ekg
    name: Preset
    presets:
      Tea: 185 °F
      Coffee: 198 °F
      Boiling: 212 °F
```

Shows `Custom` when the target isn't one of the presets. Picking a preset only
sets the target; it never turns the kettle on.

### Power switch

```yaml
switch:
  - platform: stagg_ekg
    power:
      name: Power
```

The water heater already turns the kettle on and off, but Home Assistant's device
page shows no toggle for it. This adds one, with the same checks: it won't turn on
off its base or after a low water shutoff. It is never restored after a restart.

> [!WARNING]
> Anything that turns on a group of switches can now start the kettle.

### Hold and C/F

This component only reads the hold and C/F switches. No message was found that sets
hold. The kettle's display may follow the unit in a temperature command, but that
isn't confirmed. Home Assistant converts temperatures to your own unit either way.

### Fill level

The kettle has no scale or level sensor, so `water_amount` and `fill_level` are
worked out from how fast the water heats. They need about 50 °F (28 °C) of steady
heating, so a kettle that starts cool gives an estimate 30 to 60 °F before it is ready.

They read unknown whenever the answer isn't clear:

- before it has heated enough, or when it started hot and only needed topping up
- once the kettle is lifted, since some may have been poured out
- when the temperature drops suddenly, since cold water was probably added
- after it has cooled below 100 °F, when added water no longer shows

The default was set with 300 g and 900 g on one 120 V kettle, and gave 510 g for
500 g. Other kettles and mains voltages heat at a different speed, so calibrate yours.
Heat two known amounts from cool, and note the average rate in °F per second between
about 30 °F above the start and 15 °F below the target:

```yaml
stagg_ekg:
  fill_calibration:
    heat: 470     # (grams 2 - grams 1) / (1 / rate 2 - 1 / rate 1)
    offset: 6     # grams 1 - heat / rate 1
```

### Low water shutoff

```yaml
stagg_ekg:
  low_water_shutoff:
    rise_limit: 3 °F/s   # the default. °C/s works too
```

It is off unless `low_water_shutoff:` is there. Less water heats up faster, so a very fast rise means the kettle is nearly empty.
When it sees one, it turns the kettle off and refuses to turn it on again until
the kettle has been lifted.

> [!CAUTION]
> **Treat this as a backup, not as protection against an empty kettle.** The
> temperature reading lags about 20 seconds behind the heater, so it can't react
> any sooner than that. It hasn't been tested with a completely empty kettle.

Measured on one kettle: at most 1.4 °F/s with 500 g of water, 2.4 °F/s with 300 g,
and 4.4 to 5.0 °F/s with roughly 160 g.

## Home Assistant

Automations for a Live Activity, a "turn the kettle on?" question in the
morning, and dashboard cards are in
**[docs/HOME_ASSISTANT.md](docs/HOME_ASSISTANT.md)**.

## How it works

The protocol, and how it was found, is in **[docs/PROTOCOL.md](docs/PROTOCOL.md)**.

The kettle logic has no ESPHome dependencies and is tested against a simulated
kettle:

```sh
g++ -std=c++20 -I components/stagg_ekg tests/test_kettle_link.cpp -o /tmp/test && /tmp/test
```

## Credits

- [tlyakhov/fellow-stagg-ekg-plus](https://github.com/tlyakhov/fellow-stagg-ekg-plus)
  and [levi/stagg-ekg-plus-ha](https://github.com/levi/stagg-ekg-plus-ha)
  worked out the Bluetooth protocol of the EKG+. The original kettle's serial
  messages use the same numbering.

## License

[MIT](LICENSE)
