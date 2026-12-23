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
| `24` | 14 s | Byte 9 drifts slowly between 39 and 51, falls while the room warms up and rises while it cools down. Possibly relative humidity in %: 43 to 44 on a unit at 25.7 °C in a room where a hygrometer showed 52 % (the same air at 25.7 °C has about 44 %), but idle warm units read higher than that would explain. Not confirmed; published as `Room humidity`. Byte 10 bit `0x10` was set while WindFree was on, like the bit in `23`. |
| `25` | 14 s | Byte 8 is `03` or `00`: `00` only on two units that were on without asking for heat during one start of the compressor, `03` on every unit in all later logs, also on units that were off. Unknown. |
| `2d` | 14 s | All zero. |
| `2f` | 14 s | *Inferred, checked against `20`:* 16-bit values in 0.1 °C: bytes 4-5 the unit's own working target (set temperature + 3 °C while heating: set 26 gives 29.0; 40.0 while Fast was on), 6-7 room temperature, 8-9 pipe in, 10-11 pipe out. |
| `40` | 14 s | *Inferred:* the capacity the unit asks of the outdoor unit. Byte 9 = capacity of the unit in its present mode: `1b` (27) heating, `15` (21) cooling, `0d` (13) cooling with WindFree, on units rated 3.2 kW heating and 2.5 kW cooling, so about 0.12 kW per step. Byte 11 low three bits = level: 0 while the unit gets nothing (also while it asks but the compressor has not started), 7 from about 15 s after a start, 5 or 4 once the room is about 1 K past the working target, 0 near 2 K past it. The total in `f3` followed: 3.2 kW with one unit at 7 or 5, 6.4 kW with two at 7, 1.8 kW (9/16) with one at 4, 2.5 kW for one unit cooling. Levels 1 to 3 and 6 were not seen. Bytes 4 and 8 always `20` and `60`. Published as `Capacity request`. |
| `ef` | 14 s | Constant `ff 09 de`. |
| `1c` | 14 s | Pages, byte 4 = page 0 to 8, one page per message, so each page comes every two minutes. Page 5: bytes 5-6 fan speed in rpm. Page 2: bytes 5 to 7 a number that differs per unit (7232249, 7232382, 7232603 and 7232798 here: serial numbers?). *Inferred:* page 2 bytes 9-10 = filter counter: 10000 on all four units while all four showed the filter alarm, 0 eight minutes after "filter reset" on the remote of one unit and 5 nineteen minutes after that (16 minutes after two more resets). Published as `Filter usage`, 10000 = 100 %; what one count is in time is not known (minutes of running, by the look of it). *Inferred:* pages 7 and 8 hold five 16-bit values that read as decimal digits `0161`, `0559` and `0201` (page 7 bytes 5-6, 7-8, 9-10; page 8 bytes 5-6 and 10-11). E161 (mixed operation: a unit asks for the opposite mode), E559 (indoor unit stopped by an outdoor error) and E201 (communication tracking failed) are Samsung error codes, so this is probably the unit's error history; it did not change during the tests, and which slot is the newest is not known. Published as `Error history`. Pages 1, 3 and 4 are constant and the same on all units (see `21`), 0 and 6 are zero. |
| `21` | 14 s | Pages, byte 7 = page `40` to `48`, bytes 8 to 11 the data. Constant and the same on all units: pages `40` to `43` hold `93 4a 82 08 11 0c 75 ae 92 17 29 70 51 4d 0a 00`, page `48` `00 7e 00 00`, the rest zero. Identification (model or software codes?). |
| `28` | 14 s | Pages, byte 4 = page 0 to 3. Pages 0 and 1 repeat parts of the identification of `21` (`11 0c 75 ae 92` and `17 29 70 51 4d`) with byte 11 = 1, in turn with `ff` filler and byte 11 = 2 or 3. Pages 2 and 3 constant. Same on all units. `1c` pages 1 and 3 carry the same bytes again. |

## Outdoor unit to indoor units

The outdoor unit sends each of these every 5 s, alternating between two indoor addresses.

| Cmd | Content |
|-----|---------|
| `c0` | Decoded by `samsung_ac` for its log: 4 operation mode, 6 bit `0x80` four-way valve (on = heating) and bit `0x04` compressor, 8 outdoor temperature + 55, 10 discharge temperature + 55, 11 condenser temperature + 55. The component reads temperatures above 72 °C as Fahrenheit and prints negative ones as 250 and up; take the byte minus 55. *Inferred:* in byte 4, bit `0x80` = at least one indoor unit is switched on (it dropped for the seconds in which all four were off), bit `0x02` = compressor running, bit `0x08` always set: `88` standby, `8a` running. The four-way valve stays energised for about a minute after a stop in heating. |
| `c1` | 8 compressor sump temperature + 55; `ff` on a unit without this sensor (seen on a single split). |
| `c3` | *Inferred:* byte 7 = target speed of the outdoor fan in 10 rpm. `37`, `3e` and `41` (550, 620, 650) were each followed by the fan speed of `f0` settling within 10 rpm of it, `00` by the fan stopping. Other bytes zero. |
| `a5` | *Inferred:* bytes 8-9 = input power of the outdoor unit in W, averaged over the minute before: the value is renewed once a minute, about ten seconds past the minute, and read 2 W four seconds after a start, when the current already stood for 180 W. Seen: 0 while stopped, 382 and 488 at 20 Hz, about 1500 at 41 Hz, about 2900 at 68 Hz. It matches the mean current of `f3` over that minute times 230 V within 10 %. Bytes 4 to 7 `ff`. |
| `f0` | Decoded by `samsung_ac`: 4 protection flags (bit `0x20` defrost), 5 to 7 order, target and current compressor frequency in Hz, 10 error code. *Inferred:* byte 8 = outdoor fan speed in 10 rpm (ramps 0 to 650 at a start; the component keeps only its two lowest bits). Byte 9 bit `0x40` = four-way valve: it changed within 2 s of the valve bit in `c0` all six times. |
| `f1` | Four 16-bit expansion valve positions in steps, A to D. *Inferred:* valve A to D serve indoor address 00 to 03; 480 while initialising, 170 for a room that heats, 80 for an idle room. |
| `f2` | Bytes 4-5: position of a fifth expansion valve (E) in steps: 480 at rest, 0 while the compressor runs. Board `cc` drives it (see below). The outdoor unit here has four ports. |
| `f3` | 4 maximum frequency in Hz, 5 total capacity request in 0.1 kW, 8 inverter current in 0.1 A, 9 DC link voltage in 2 V. Current times this voltage is about 30 % above the power in `a5`, and current times 230 V matches it, so the current is probably the mains input current. A single split left byte 9 at 0 also while its compressor ran: for such a unit the reader takes current times 230 V as the power and reads the voltage from `f4`. The component's own power value is ten times too low. *Inferred:* the maximum frequency is a moving limit: 90 while stopped, 60 with one unit cooling, between 38 and 57 with one unit heating, and the compressor slowed down when it fell below the running frequency. Byte 6 = stage: 1 stopped, 2 starting (from about 20 s before the start and for at least the first minute), 4 running normally. Byte 10: high nibble counts 0 to 4, low nibble is a value for indoor unit 0 to 3 in turn: 10 while that unit is idle, 8 or 7 while it heats. Byte 7 moves slowly between 125 and 133, also while stopped. Unknown. |
| `f5` | *Inferred:* the outdoor unit reads out its parameter memory: byte 4 = address, one higher every 2.5 s (all 256 in eleven minutes), byte 5 and byte 11 = the content of two tables at that address. Static: 82 addresses were seen more than once, always with the same content. Values such as 60 and 90, the frequency limits seen in `f3`, are in there. |
| `f8` | To the indoor units and to `f0`: five constant pages, byte 4 = page 1 to 5. Identification codes; page 5 holds the four bytes that board `cc` reports about itself in `19`. |
| `c2`, `c5`, `ef` | Constant. |
| `c6` | To `d0`: lets a registered controller send its commands (used by `samsung_ac`). |
| `d1` | To `ad`, constant. |

Message `8d` (power, used by `samsung_ac`) never appeared on this system.

## Board `cc`

A second board in the outdoor unit. `cc` and `c8` exchange `0f` to `12` and `15` to `1b` every 5 s.
The bridge publishes the pipe temperatures of `16` to `18`. All *inferred*:

| Cmd | From | Content |
|-----|------|---------|
| `12` | `cc` | Three 16-bit valve positions in steps: expansion valves C, D and E. The first two show the same numbers as C and D in `f1`, a few seconds earlier (52, 238, 425, 480 while valve C initialised); the third is the valve of `f2`. So this board drives those three valves; A and B are on the main board. `0x2000` is added to a value while that valve is initialised (closed, then reopened), one valve after the other. |
| `12` | `c8` | The positions the main board asks for, in the same order: 480 480 480 at rest, 80 80 0 while heating, `ff` in all bytes once after each stop. |
| `16` | `cc` | Four 16-bit temperatures in 0.1 °C. |
| `17`, `18` | `cc` | Four more: `17` bytes 6 to 11 and `18` bytes 4-5 (`fe0c` = no sensor in the other places). Two temperatures per port: the main board repeats all eight in `0f` and `10` as pairs, one of `17`/`18` with one of `16`. While heating at full load the `16` values were 52 to 67 °C and the `17`/`18` values 42 to 46 °C, next to 44 to 47 °C on the indoor pipes, which fits the gas pipe (`16`) and the liquid pipe (`17`/`18`) of each port. Order, from the pairs and from the liquid pipe that fell fastest after one indoor unit stopped heating: port A = `18` bytes 4-5 with `16` bytes 10-11, B = `17` bytes 10-11 with `16` bytes 8-9, C = `17` bytes 8-9 with `16` bytes 6-7, D = `17` bytes 6-7 with `16` bytes 4-5. Ports A, B and D are backed by such an event (units 00, 01 and 03 stopped in turn, about 11 to 15 °C in 75 s), port C follows by elimination. |
| `0f`, `10` | `c8` | The eight temperatures above in whole degrees + 55, in bytes 5, 7, 9 and 11: `0f` = liquid A, gas A, liquid B, gas B; `10` = liquid C, gas C, liquid D, gas D. |
| `19` | `c8` | Byte 9 follows the current of `f3` in 0.1 A while it rises (31 to 67 matched it at ten points) and keeps its highest value when the current falls: probably the peak current since the start. 0 while stopped. Byte 4 is `40` in the messages that carry it and `41` in the others. |
| `11`, `1b` | `c8` | Constant. |
| `15`, `19`, `1b` | `cc` | Constant. `19` = `00 03 00 00 82 10 8a 15`, the identification that `f8` page 5 repeats. |

## Single split

Seen on a second system: one indoor unit AR12RXWXCWKNEU (address `00`) on its own outdoor unit
(`c8`), four logs of 20 to 60 s on one day, stopped and heating at 47 to 67 Hz. The messages above
apply, with these differences. All of it is inferred from those logs.

- No board `cc`, so no port temperatures, and no `a5` in two logs that each covered the tenth
  second of a minute: this unit does not report its own power.
- `f3` byte 9 (voltage) stays 0; current, capacity request and maximum frequency are as above.
  Byte 7 was 25 and 31 while stopped and rose from 49 to 60 while the frequency rose from 47 to
  67 Hz. Unknown.
- `f1` holds one valve: bytes 4-5 its position (480 at rest, 160 to 174 while heating), byte 6 the
  compressor frequency in Hz (the same number as `f0` byte 7), byte 8 `10` while running, byte 11 `80`.
- `c1` repeats the valve position in bytes 4-5; byte 8 (sump temperature) is `ff`.

Messages of the outdoor unit that the multi split never sent:

| Cmd | Content |
|---|---|
| `8d` | To `00` and, every half second, to `f0`: the indoor unit's state back. Byte 4 = byte 8 of `20` (power and mode), byte 5 = fan (low three bits of `20` byte 7), byte 8 = low byte of the room temperature in 0.1 °C, bytes 9-10 = pipe out temperature in 0.1 °C (both follow `2f` within a second or two). `samsung_ac` reads this message as power figures, which it does not hold here. |
| `f4` | Byte 6 = probably the DC link voltage in 2 V: 318 to 320 V while stopped, 304 to 316 V while running, the range `f3` showed on the multi split. Byte 4 `3d` while stopped, `40` and later `41` while running, byte 7 moves between 0 and 5. Unknown. |
| `82` | Two pages in turn, byte 4 = 1 or 2. Page 1 bytes 5 and 6 = compressor frequency in Hz (0 while stopped, 49, 53, 59, 67 with `f0`). Page 2 zero. |
| `a9` | Byte 8 = byte 6 of `c0` (four-way valve and compressor bits): `00` stopped, `84` heating. Byte 7 constant `8f`. |
| `80` | `00 00 00 00 05` while stopped, `00 02 00 50 05` while heating. Byte 7 is not the set temperature (it read `50` at set 21 and at set 25). Unknown. |
| `e6` | Two constant pages, `01 01 93 1a 17 11 06` and `02 03 72 3c 17 11 17`. The last three bytes read as dates (2017-11-06 and 2017-11-17), so possibly software versions. |
| `c9` | Pages that repeat identification bytes of the indoor unit's `1c` and `28`. |
| `88`, `8f` | All zero. |

## Controller to indoor unit

`samsung_ac` sends `b0` from `d0` when the outdoor unit grants it with `c6`: 4 swing, 5 room
temperature, 6 set temperature (bits 4 to 0) and fan (bits 7 to 5), 7 mode, 8 power, 9 `21`.

Not found on the bus:

- **Display light, beep, auto clean and Single user.** Toggling them with the remote changed nothing in any message (Single user: one short log).
- **Usage.** On a multi-split the remote's Usage option shows the hours a unit has run since it was
  switched on (0.4, then 0.5). Pressing it changed nothing on the bus, and no message counts that way.
- **A command for WindFree, quiet or sleep.** The state of WindFree is visible (`23`), a command to
  set it is not known. The `a0` command of wired remotes (link above) has the same layout as `b0`
  and carries sleep, quiet, filter reset and blade position bits; whether `b0` accepts them is untested.

Pressing any button on the infrared remote makes the unit take over the remote's whole state (set
temperature, fan, mode), so a remote can undo changes made over the bus.
