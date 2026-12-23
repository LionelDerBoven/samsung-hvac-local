# Non-NASA protocol notes

What is known about the older Samsung F1/F2 protocol ("non-NASA"), beyond what the `samsung_ac`
component decodes. Samsung does not document it. Everything marked *inferred* was worked out from
bus logs of one system: an AJ080RCJ4EG outdoor unit (multi-split, 2019) with four AR09RXWXCWKNEU
indoor units, heating and cooling, in December 2026. Treat it as a starting point and check it
against your own logs. Corrections are welcome.

The bridge reads the inferred values in `components/hvac_local/non_nasa.h`.

## Frames

9600 baud, 8E1. Every message has 14 bytes:

| Byte | Meaning |
|------|---------|
| 0 | `0x32` start |
| 1 | source address |
| 2 | destination address |
| 3 | command |
| 4 to 11 | data |
| 12 | checksum: XOR of bytes 1 to 11 |
| 13 | `0x34` end |

Byte numbers below are these frame positions. The same framing is used on the F3/F4 bus of wired
remotes, at 2400 baud and with other commands, see
[DannyDeGaspari/Samsung-HVAC-buscontrol](https://github.com/DannyDeGaspari/Samsung-HVAC-buscontrol).

Addresses seen: `c8` outdoor unit, `00` to `03` indoor units, `d0` the controller address the
bridge registers as, `cc` a second board of the outdoor unit (see below), `ad` and `f0` only as
destinations of outdoor broadcasts.

To log whole frames, set `debug_log_messages_raw: true` under `samsung_ac:` with the `samsung_ac`
log level at `DEBUG`. The decoded log (`debug_log_messages`) hides bytes the component does not use.

## Indoor unit to outdoor unit

| Cmd | Period | Content |
|-----|--------|---------|
| `20` | 1.4 s | State. Decoded by `samsung_ac`: 4 set temperature + 55, 5 room temperature + 55, 6 pipe in + 55, 7 swing (bits 7 to 3) and fan (bits 2 to 0), 8 power (bit 7) and mode, 11 pipe out + 55. *Inferred:* byte 9 bits `0x0c` are set while the unit asks for heating or cooling; bit `0x10` is the filter alarm (cleared the second "filter reset" was pressed on the remote; the wired-remote protocol linked above has the same bit in its status reply). |
| `23` | 14 s | *Inferred:* byte 7 = fan speed in 10 rpm (matches the exact value in `1c` page 5). Byte 4 bit `0x10` = WindFree active (appeared 9 s after WindFree was switched on with the remote, gone 12 s after it was switched off; one test). Byte 4 bit `0x20` = Quiet; the remote's Comfort option sets the same bit and also the fan to low. Byte 4 bits `0x03` both set = Fast (the fan value in `20` is then 7, which `samsung_ac` calls Turbo). Each seen once, set with the remote while heating. Byte 11 always `03`. |
| `24` | 14 s | Byte 9 drifts slowly between 39 and 51, falls while the room warms up and rises while it cools down. Possibly relative humidity in %: 43 to 44 on a unit at 25.7 °C in a room where a hygrometer showed 52 % (the same air at 25.7 °C has about 44 %), but idle warm units read higher than that would explain. Not confirmed; published as `Room humidity`. |
| `25` | 14 s | Byte 8 is `03` on two units and `00` on two, changed once. Unknown. |
| `2d` | 14 s | All zero. |
| `2f` | 14 s | *Inferred, checked against `20`:* 16-bit values in 0.1 °C: bytes 4-5 the unit's own working target (set temperature + 3 °C while heating: set 26 gives 29.0), 6-7 room temperature, 8-9 pipe in, 10-11 pipe out. |
| `40` | 14 s | Bytes 4 to 9 `20 00 00 00 60 1b` (byte 9 `15` while cooling, `0d` while cooling with WindFree). Byte 11: `47` while the unit gets heat, `40` otherwise, `45` seen once in between. |
| `ef` | 14 s | Constant `ff 09 de`. |
| `1c` | 14 s | Pages, byte 4 = page 0 to 8, one page per message. Page 5: bytes 5-6 fan speed in rpm. Page 2: differs per unit (serial number?). Pages 7 and 8: values 353, 513 and 1369, constant per unit (stepper positions?). Others constant. |
| `21` | 14 s | Pages, byte 7 = page `40` to `48`. Constant and the same on all units (identification of the outdoor unit?). |
| `28` | 14 s | Pages, byte 4 = page 0 to 3. Same on all units; pages 0 and 1 changed when the compressor started. Unknown. |

## Outdoor unit to indoor units

The outdoor unit sends each of these every 5 s, alternating between two indoor addresses.

| Cmd | Content |
|-----|---------|
| `c0` | Decoded by `samsung_ac` for its log: 4 operation mode (`88` standby, `8a` running), 6 bit `0x80` four-way valve (on = heating) and bit `0x04` compressor, 8 outdoor temperature + 55, 10 discharge temperature + 55, 11 condenser temperature + 55. The component reads temperatures above 72 °C as Fahrenheit and prints negative ones as 250 and up; take the byte minus 55. |
| `c1` | 8 compressor sump temperature + 55. |
| `c3` | Byte 7: `00` while stopped, `37` then `41` after a start. Unknown. |
| `a5` | *Inferred:* bytes 8-9 = input power of the outdoor unit in W, renewed once a minute, about ten seconds past the minute, and lagging like an average of the minute before. Seen: 0 while stopped, 382 at 20 Hz, about 1500 at 41 Hz, about 2900 at 68 Hz. It matches the current of `f3` times 230 V within 10 % in steady state. Bytes 4 to 7 `ff`. |
| `f0` | Decoded by `samsung_ac`: 4 protection flags (bit `0x20` defrost), 5 to 7 order, target and current compressor frequency in Hz, 10 error code. *Inferred:* byte 8 = outdoor fan speed in 10 rpm (ramps 0 to 650 at a start; the component keeps only its two lowest bits). Byte 9 `40` from shortly before a start until shortly after a stop. |
| `f1` | Four 16-bit expansion valve positions in steps, A to D. *Inferred:* valve A to D serve indoor address 00 to 03; 480 while initialising, 170 for a room that heats, 80 for an idle room. |
| `f2` | Bytes 4-5: a fifth valve position (480 at initialisation, then towards 0). Unknown which valve. |
| `f3` | 4 maximum frequency in Hz, 5 total capacity request in 0.1 kW, 8 inverter current in 0.1 A, 9 DC link voltage in 2 V. Current times this voltage is about 30 % above the power in `a5`, and current times 230 V matches it, so the current is probably the mains input current. The component's own power value is ten times too low. |
| `f5`, `f8` | Counters and constant pages (identification). Unknown. |
| `c2`, `c5`, `ef` | Constant. |
| `c6` | To `d0`: lets a registered controller send its commands (used by `samsung_ac`). |
| `d1` | To `ad`, constant. |

Message `8d` (power, used by `samsung_ac`) never appeared on this system.

## Board `cc`

`cc` and `c8` exchange `0f` to `12` and `15` to `1b` every 5 s. *Inferred from value ranges only:*
`16`, `17` and `18` from `cc` carry 16-bit temperatures in 0.1 °C, four per message (`fe0c` = no
sensor): around 45 °C in `16` and around 29 °C in `17` and `18` while heating, which fits gas and
liquid pipe temperatures per indoor port. `12` carries three valve positions. Not used by the bridge.

## Controller to indoor unit

`samsung_ac` sends `b0` from `d0` when the outdoor unit grants it with `c6`: 4 swing, 5 room
temperature, 6 set temperature (bits 4 to 0) and fan (bits 7 to 5), 7 mode, 8 power, 9 `21`.

Not found on the bus:

- **Display light, beep, auto clean and Single user.** Toggling them with the remote changed nothing in any message (Single user: one short log).
- **A command for WindFree, quiet or sleep.** The state of WindFree is visible (`23`), a command to
  set it is not known. The `a0` command of wired remotes (link above) has the same layout as `b0`
  and carries sleep, quiet, filter reset and blade position bits; whether `b0` accepts them is untested.

Pressing any button on the infrared remote makes the unit take over the remote's whole state (set
temperature, fan, mode), so a remote can undo changes made over the bus.
