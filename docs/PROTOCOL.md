# Protocol
This is what CON4 uses on a `MY-EKG-100 Display Panel V1.1` board, which has a Cmsemicon CMS80F26181 on it. It's serial at 9600 baud, 8N1.

> [!CAUTION]
> If you want to try messages that aren't listed here, take the kettle off the base first so it can't heat.

## Messages
Both directions use the same format:

```
EF <type> <1 or 2 bytes> <even sum> <odd sum>
```

The sums add up every other byte before them, starting with `EF`, and keep the lowest 8 bits. For example, `EF 01 C6 01`:

```
even: EF + C6 = B5      odd: 01 + 01 = 02      ->  EF 01 C6 01 B5 02
```

## Waking it up
When the kettle gets power, it only sends `EF 0A 00 EF 0A` every 3 seconds. It ignores everything else until you reply with:

```
EF 09 0A F9 09
```

`09` seems to mean "got it", and `0A` is the message you got. It doesn't remember this, so you have to do it again every time it loses power. Using the Bluetooth menu can also put it back to sleep.

## From the kettle
Once it's awake, it sends all of these about once a second:

| Type | Bytes | Meaning |
|---|---|---|
| `00` | 1 | Power, 1 = on |
| `01` | 1 | Hold switch, 1 = on |
| `02` | 2 | Target temperature, then the unit (1 = °F, 0 = °C) |
| `03` | 2 | Water temperature, then the unit. Doesn't update while the kettle is lifted |
| `04` | 2 | Hold time left in seconds, low byte first |
| `05` | 2 | Stopwatch in seconds, low byte first. `FF FF` = not running |
| `06` | 1 | 1 = reached the target |
| `07` | 1 | Unknown, always 0 |
| `08` | 1 | 1 = on the base |

The hold time starts at 3600 with the hold switch on, or 300 with it off, once the water reaches the target. Lifting the kettle starts it over. When it runs out the kettle stops heating, but it still says that it's on, and the time goes back to 3600 or 300 and stays there.

## To the kettle
| Command | Message |
|---|---|
| Turn on | `EF 00 01 F0 00` |
| Turn off | `EF 00 00 EF 00` |
| Set the target | `EF 01 <degrees> <unit> <sums>` |

There's no reply to these, so watch the messages above to see if it worked. For the target, use the same unit that the kettle is sending.

## What we don't know
- **If you can change the unit.** Sending 92°C to a kettle set to °F gave a target of 104°F, which is the minimum in °F, but it's also 40°C, the minimum in °C. The screen did change units when I switched back and forth quickly.
- **If you can change the hold time or stopwatch.** Sending types `02` to `07` didn't do anything, so they're probably read only.
