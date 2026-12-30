# Protocol

What CON4 speaks on a `MY-EKG-100 Display Panel V1.1` board. The board's
controller is a Cmsemicon CMS80F26181.

Serial, 9600 baud, 8N1.

## Messages

Both directions use the same format:

```
EF <type> <payload, 1 or 2 bytes> <even sum> <odd sum>
```

The two sums add up alternate bytes of everything before them, starting with `EF`,
modulo 256. For `EF 01 C6 01`:

```
even: EF + C6 = B5      odd: 01 + 01 = 02      ->  EF 01 C6 01 B5 02
```

## From the kettle

While asleep, the kettle only sends `EF 0A 00 EF 0A`, every 3 seconds. Once
awake, it sends all of these about once a second:

| Type | Payload | Meaning |
|---|---|---|
| `00` | 1 | Power: 1 = on |
| `01` | 1 | Hold switch: 1 = on |
| `02` | 2 | Target temperature, then unit: 1 = °F, 0 = °C |
| `03` | 2 | Water temperature, then unit. Frozen while the kettle is lifted |
| `04` | 2 | Seconds left keeping the water warm, low byte first. Starts when the target is reached, at 3600 with the hold switch on or 300 with it off. When it runs out it goes back to the full time and stops, and the power message still says on. Lifting the kettle starts it over |
| `05` | 2 | Brew stopwatch in seconds, low byte first. `FF FF` = not running |
| `06` | 1 | Becomes 1 when the water reaches the target |
| `07` | 1 | Unknown. Has always been 0 |
| `08` | 1 | On its base: 1 = yes |

The unit follows the kettle's C/F switch.

## To the kettle

| Command | Message |
|---|---|
| Turn on | `EF 00 01 F0 00` |
| Turn off | `EF 00 00 EF 00` |
| Set the target | `EF 01 <degrees> <unit> <sums>` |

- Send the degrees **in the unit the kettle is currently reporting**, with the matching
  unit byte.
- What a different unit byte does isn't settled. Sending 92 with the °C unit to a kettle
  set to °F gave a target of 104 °F, its minimum, which is also 40 °C, the minimum in °C.
  When the unit byte was alternated quickly, the display was seen changing units.
- There is no acknowledgement. Watch the status messages to see if it worked.
- After losing power, the target goes back to 212 °F.

### Tried without any effect

- One- and two-byte messages with types `02` to `07`, to start or stop the
  stopwatch or change the hold time. Those look read-only.
- Alternating the unit byte quickly, to start the hidden Wormy game the way the
  C/F switch does.

## Waking the link

After power-on the kettle repeats `EF 0A 00 EF 0A` and ignores its connector until
something answers with:

```
EF 09 0A F9 09
```

Type `09` appears to mean "got it", with the type being acknowledged as its payload,
so this says "I heard your `0A`". The status messages start about a quarter of a
second later.

Tested by sending candidates one at a time: `EF 08 DE` and `EF 09 00` to `EF 09 09`
did nothing. The kettle doesn't remember it. After a power cut it stays asleep until
it is answered again. Using the Bluetooth menu can also put it back to sleep.

## How this was found

Listening on CON4 showed only the heartbeat. Its last two bytes repeat the first
two, which pointed to the alternating checksum that the EKG+ uses over Bluetooth.
Sending every one-byte message with that checksum, in order, with the kettle off
its base, woke it up within two minutes, and testing them one by one later showed which
one did it. The status messages then lined up with the
numbering that others had already worked out for the EKG+:

- [tlyakhov/fellow-stagg-ekg-plus](https://github.com/tlyakhov/fellow-stagg-ekg-plus)
- [levi/stagg-ekg-plus-ha](https://github.com/levi/stagg-ekg-plus-ha)

If you try messages that aren't listed here, **take the kettle off its base
first**. It can't heat like that.
