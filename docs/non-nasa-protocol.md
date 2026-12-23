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
| `1c` | 14 s | Pages, byte 4 = page 0 to 8, one page per message, so each page comes every two minutes. Page 5: bytes 5-6 fan speed in rpm. Page 2: bytes 5 to 7 a number that differs per unit (7232249, 7232382, 7232603 and 7232798 here: serial numbers?). *Inferred:* page 2 bytes 9-10 = filter counter: 10000 on all four units while all four showed the filter alarm, 0 eight minutes after "filter reset" on the remote of one unit and 5 nineteen minutes after that (16 minutes after two more resets). Published as `Filter usage`, 10000 = 100 %; On a single split the counter rose by 5 every 30 minutes while the unit was on (four times in a row), so one count is 6 minutes and 10000 is 1000 hours. *Inferred:* pages 7 and 8 hold five 16-bit values that read as decimal digits `0161`, `0559` and `0201` (page 7 bytes 5-6, 7-8, 9-10; page 8 bytes 5-6 and 10-11). E161 (mixed operation: a unit asks for the opposite mode), E559 (indoor unit stopped by an outdoor error) and E201 (communication tracking failed) are Samsung error codes, so this is probably the unit's error history; it did not change during the tests, and which slot is the newest is not known. Published as `Error history`. Pages 1, 3 and 4 are constant and the same on all units (see `21`), 0 and 6 are zero. |
| `21` | 14 s | Pages, byte 7 = page `40` to `48`, bytes 8 to 11 the data. Constant and the same on all units: pages `40` to `43` hold `93 4a 82 08 11 0c 75 ae 92 17 29 70 51 4d 0a 00`, page `48` `00 7e 00 00`, the rest zero. Identification (model or software codes?). |
| `28` | 14 s | Pages, byte 4 = page 0 to 3. Pages 0 and 1 repeat parts of the identification of `21` (`11 0c 75 ae 92` and `17 29 70 51 4d`) with byte 11 = 1, in turn with `ff` filler and byte 11 = 2 or 3. Pages 2 and 3 constant. Same on all units. `1c` pages 1 and 3 carry the same bytes again. |

## Outdoor unit to indoor units

The outdoor unit sends each of these every 5 s, alternating between two indoor addresses.

| Cmd | Content |
|-----|---------|
| `c0` | Decoded by `samsung_ac` for its log: 4 operation mode, 6 bit `0x80` four-way valve (on = heating) and bit `0x04` compressor, 8 outdoor temperature + 55, 10 discharge temperature + 55, 11 condenser temperature + 55. The component reads temperatures above 72 °C as Fahrenheit and prints negative ones as 250 and up; take the byte minus 55. *Inferred:* in byte 4, bit `0x80` = at least one indoor unit is switched on (it dropped for the seconds in which all four were off), bit `0x02` = compressor running, bit `0x08` always set: `88` standby, `8a` running. The four-way valve stays energised for about a minute after a stop in heating. |
| `c1` | 8 compressor sump temperature + 55; `ff` on a unit without this sensor (seen on a single split). |
| `c3` | *Inferred:* byte 7 = target speed of the outdoor fan in 10 rpm. `37`, `3e` and `41` (550, 620, 650) were each followed by the fan speed of `f0` settling within 10 rpm of it, `00` by the fan stopping. Other bytes zero. |
| `a5` | *Inferred:* bytes 8-9 = input power of the outdoor unit in W, averaged over the minute before: the value is renewed once a minute (at a second that changes from one day to the next) and read 2 W four seconds after a start, when the current already stood for 180 W. Seen: 0 while stopped, 382 and 488 at 20 Hz, about 1500 at 41 Hz, about 2900 at 68 Hz. It matches the mean current of `f3` over that minute times the mains voltage within a few percent from about 3 A up, and is lower at low load (see [Checked against a sub-meter](#checked-against-a-sub-meter)). Bytes 4 to 7 `ff`. |
| `f0` | Decoded by `samsung_ac`: 4 protection flags (bit `0x20` defrost), 5 to 7 order, target and current compressor frequency in Hz, 10 error code. *Inferred:* byte 8 = outdoor fan speed in 10 rpm (ramps 0 to 650 at a start; the component keeps only its two lowest bits). Byte 9 bit `0x40` = four-way valve: it changed within 2 s of the valve bit in `c0` all six times. |
| `f1` | Four 16-bit expansion valve positions in steps, A to D. *Inferred:* valve A to D serve indoor address 00 to 03; 480 while initialising, 170 for a room that heats, 80 for an idle room. |
| `f2` | Bytes 4-5: position of a fifth expansion valve (E) in steps: 480 at rest, 0 while the compressor runs. Board `cc` drives it (see below). The outdoor unit here has four ports. |
| `f3` | 4 maximum frequency in Hz, 5 total capacity request in 0.1 kW, 8 input current of the unit in 0.1 A, 9 DC link voltage in 2 V (see [Checked against a sub-meter](#checked-against-a-sub-meter) for both). A single split left byte 9 at 0 also while its compressor ran and sends the voltage in `f4`. The component's own power value is ten times too low. *Inferred:* the maximum frequency is a moving limit: 90 while stopped, 60 with one unit cooling, between 38 and 57 with one unit heating, and the compressor slowed down when it fell below the running frequency. Byte 6 = stage: 1 stopped, 2 starting (from about 20 s before the start and for at least the first minute), 4 running normally. Byte 10: high nibble counts 0 to 4, low nibble is a value for indoor unit 0 to 3 in turn: 10 while that unit is idle, 8 or 7 while it heats. Byte 7 moves slowly between 125 and 133, also while stopped. Unknown. |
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
(`c8`): four logs of 20 to 60 s and one of two hours on the same day, with two stops, one start and
90 minutes of heating at 30 to 81 Hz. The messages above apply, with these differences. All of it
is inferred from those logs.

- No board `cc`, so no port temperatures, and no `a5` in two logs that each covered the tenth
  second of a minute: this unit does not report its own power.
- `f3` byte 9 (voltage) stays 0; current, capacity request and maximum frequency are as above.
  Byte 4 (maximum frequency) is 100 while stopped and 78 or 81 while running. Byte 6 (stage) is 0
  stopped, 1 starting, 2 running. Byte 7 follows the compressor frequency while it runs (40 at
  30 Hz, 48 at 44 Hz, 59 at 68 Hz, 66 at 81 Hz, so about 26.5 + 0.49 x Hz) and falls to between 31
  and 36 within two minutes of a stop. Unknown.
- `f1` holds one valve: bytes 4-5 its position (480 at rest, 160 to 174 while heating), byte 6 the
  compressor frequency in Hz (the same number as `f0` byte 7), byte 8 `10` while running, byte 11 `80`.
- `c1` repeats the valve position in bytes 4-5; byte 8 (sump temperature) is `ff`.

Messages of the outdoor unit that the multi split never sent:

| Cmd | Content |
|---|---|
| `8d` | To `00` and, every half second, to `f0`: the indoor unit's state back. Byte 4 = byte 8 of `20` (power and mode), byte 5 = fan (low three bits of `20` byte 7), byte 8 = low byte of the room temperature in 0.1 °C, bytes 9-10 = pipe out temperature in 0.1 °C (both follow `2f` within a second or two). `samsung_ac` reads this message as power figures, which it does not hold here. |
| `f4` | Byte 6 = DC link voltage in 2 V: 322 to 328 V while stopped, 304 to 324 V while running, the same range and the same ratio to the mains voltage as `f3` byte 9 of the multi split. Byte 4 minus 55 is possibly the temperature of the inverter heat sink: 5 to 6 while stopped at 3 to 4 °C outside, 8 at 0.4 kW, 10 to 11 at 1 kW, back to 6 within a minute of a stop, while the fan still ran. Byte 7 is 0 while stopped, jumps between 0 and 4 at low load and stays at 3 or 4 at higher load. Unknown. |
| `82` | Two pages in turn, byte 4 = 1 or 2. Page 1 bytes 5 and 6 = compressor frequency in Hz (0 while stopped, 49, 53, 59, 67 with `f0`), byte 9 constant `2a`. Page 2 zero. |
| `a9` | Byte 8, low bits = steps of a start in heating: `01` from 20 s before the compressor starts, `02` six minutes later, `04` three minutes after that; the compressor stayed at 45 Hz or below until `04` and sped up within 10 s of it. Bit `0x80` was set a minute after `04` and stayed until the stop; a log that began mid-run showed `82`. `00` while stopped. Seen at one start. Byte 7 constant `8f`. |
| `80` | Byte 5 = stage, as `f3` byte 6. Byte 7 counts the steps of a start: `00`, `10`, `20`, `30` at 12 s intervals around the start of the compressor, `50` from two minutes later, and it keeps `50` after a stop. Byte 8 follows a stop: `02` for 62 s (the outdoor fan runs on), `03` until 3 min 7 s after the stop (probably the restart lock of the compressor), then `05`; both stops gave the same times to the second. |
| `f5` | The parameter readout of the multi split (byte 4 address, bytes 5 and 11 content) with more in it: bytes 6 to 9 constant `64 50 55 36`, byte 10 = highest input current since the compressor started, in 0.1 A (it followed `f3` byte 8 upwards, kept 20 while the current fell to 10, ended at 43 and went to 0 at the stop), like `19` byte 9 of the multi split. |
| `c5` | Byte 6 counts up during a long heating run: 1 after 15 minutes, then one more every 7 to 8 minutes (10 after 82 minutes), 0 from the stop. A run of about 45 minutes that ended at 1 shows it is no plain clock. Possibly the counter that leads to a defrost; none happened (3 °C outside, coil at 2 to 3 °C). Byte 5 is `80` for 25 s, starting 20 s after a stop. All zero on the multi split. |
| `c2` | Byte 11 is `10`, then `20`, for 12 s each just before the compressor starts, else `00`. Byte 4 `60` (`33` on the multi split). |
| `db` | Only when the unit is switched off: the indoor unit sends pages 1, 1, 2 and 3 within a second (byte 4 = page, byte 6 `04`), the outdoor unit answers once with page 1, all zero. Page 3 bytes 7-8 hold a 16-bit number, low byte first: 23594 after 92.9 minutes switched on, 11403 after an earlier session of unknown length. 256 per minute would make it 92.2 and 44.5 minutes. Run time of the session, or the figure the remote's Usage option shows; not settled. |
| `e6` | Two constant pages, `01 01 93 1a 17 11 06` and `02 03 72 3c 17 11 17`. The last three bytes read as dates (2017-11-06 and 2017-11-17), so possibly software versions. |
| `c9` | Pages that repeat identification bytes of the indoor unit's `1c` and `28`. |
| `88`, `8f` | All zero. |

The indoor unit's `25` behaves differently here: byte 8 is `03` only for 25 s after each stop of the
compressor and byte 4 turns `01` about six minutes after the unit is switched off, until it is
switched on again. Unknown.

Checked the other way round against a two-hour log of the multi split (127 255 messages, four
indoor units, mostly stopped, with 14 minutes of heating at up to 2.8 kW at the end):

- `80`, `82`, `88`, `8d`, `8f`, `a9`, `c9`, `e6`, `f4` and `db` do not occur once.
- `c5` is all zero in all 5594 messages, through the heating run too. That run was shorter than the
  15 minutes the single split needed for its first count, so the counter is not ruled out there.
- `c2` never changes: `33 00 00 00 00 ff 00 00`, also at the start of the compressor.
- `f5` bytes 6 to 10 are zero: 256 addresses in turn with content in bytes 5 and 11 only.
- `25` byte 8 is `03` in 1955 of 1960 messages and `00` in the other five, so it does not mark the
  25 s after a stop there.

So the start steps, the stop steps and the session number of `db` are known from the single split
only.

## Checked against a sub-meter

Both systems run behind one MID sub-meter (it shows W, VA, var, A, V and the power factor). On
2026-12-23 it was photographed 19 times in two hours while the bus was logged: the single split
heating alone at 340 to 1040 W, then the multi split alone, rising to 2.8 kW. The mains voltage
was 240.6 to 242.8 V throughout, so nothing below is tested at other voltages.

- **DC link voltage** (`f3` byte 9, `f4` byte 6): 1.35 times the mains voltage while the compressor
  is stopped (322 to 330 V on both units) and about 1.30 times while it runs. Running, single
  readings scatter by 3 % either way (302 to 324 V), so they have to be averaged. While the multi
  split drew 11 to 12 A, the DC link of the stopped single split next to it fell from 326 to 318 to
  320 V: it follows the voltage at the unit. The bridge estimates the mains voltage this way,
  averaged over five minutes; replayed over the logs of that day the estimate stayed within 0.5 %
  of the meter.
- **Current** (`f3` byte 8): equal to the meter within about 0.1 A at fourteen readings from 2.7 to
  11.4 A, on both units.
- **Low load.** Twice, with the single split at 44 and 45 Hz, the bus said 1.9 and 2.1 A where the
  meter showed 1.41 and 1.59 A at a power factor of 0.99. The likely reason is that the unit does
  not correct its power factor at low load and the meter's current leaves the harmonics out: its VA
  is always the root of W² + var², and its reactive power fell from 125 var (both units at rest)
  to 26 to 39 var in exactly these two readings and was back at 104 to 112 var at higher load,
  which is what a rectifier without correction does. Then the bus current is the true one and the
  power factor was 0.74 and 0.76. The multi split fits: its current fell from 2.7 to 2.3 A while
  the compressor sped up and the DC link rose by 5 V at that moment, and `a5` for the minute
  before was 0.78 of current times voltage. Not confirmed with a true RMS meter.
- **Power without `a5`.** Current times mains voltage was within 2.5 % of the meter from 3.0 to
  4.3 A (eleven readings). The bridge multiplies by 0.75 up to 2.0 A and by a factor that rises to
  1 at 2.5 A; where between 2.1 and 3.0 A the correction really sets in was not measured. Replayed
  over the log, that estimate was within 2.5 % of the meter at twelve readings and 5 % above it at
  one (2.1 A), and counted 1.16 kWh where the meter counted 1.2 kWh for both systems.
- **`a5`** lags by up to a minute, so it cannot be compared with single meter readings while the
  load changes. Over the run the bridge counted 0.35 kWh from it and the meter 0.3 kWh (it shows
  0.1 kWh steps).
- **At rest** the meter shows 23 to 31 W, 0.5 A and a power factor of 0.2 for both systems
  together, while both units report no current and no power.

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
