# Non-NASA protocol notes

What is known about the older Samsung F1/F2 protocol ("non-NASA"), beyond what the `samsung_ac`
component decodes. Samsung does not document it. Everything marked *inferred* was worked out from
bus logs of two systems made in 2019, heating and cooling, in December 2026:

- a multi split: an AJ080RCJ4EG outdoor unit with four AR09RXWXCWKNEU indoor units,
- a single split: an AR12RXWXCWKNEU indoor unit on an AR12RXWXCWKX outdoor unit. Most tables below
  describe the multi split; [Single split](#single-split) says what differs.

The logs are short ones from one day and one of twelve hours without a gap from the night after it
(1.17 million messages, outdoor air at 3 to 7 °C): the single split heating all night, the multi
split in 63 thermostat cycles.

Treat it as a starting point and check it against your own logs. Corrections are welcome.
[Open questions](#open-questions) lists what is still a guess and what is not understood at all.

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
bridge registers as, `cc` a second board of the multi split's outdoor unit (see below), `ad` and
`f0` only as destinations of outdoor broadcasts.

To log whole frames, set `debug_log_messages_raw: true` under `samsung_ac:` with the `samsung_ac`
log level at `DEBUG`. The decoded log (`debug_log_messages`) hides bytes the component does not use.

## Indoor unit to outdoor unit

| Cmd | Period | Content |
|-----|--------|---------|
| `20` | 1.4 s | State. Decoded by `samsung_ac`: 4 set temperature + 55, 5 room temperature + 55, 6 pipe in + 55, 7 swing (bits 7 to 3) and fan (bits 2 to 0), 8 power (bit 7) and mode, 11 pipe out + 55. *Inferred:* byte 9 bits `0x0c` are set while the unit asks for heating or cooling; bit `0x10` is the filter alarm (cleared the second "filter reset" was pressed on the remote; the wired-remote protocol linked above has the same bit in its status reply). |
| `23` | 14 s | *Inferred:* byte 7 = fan speed in 10 rpm (matches the exact value in `1c` page 5). Byte 4 bit `0x10` = WindFree active (appeared 9 s after WindFree was switched on with the remote, gone 12 s after it was switched off; one test). Byte 4 bit `0x20` = Quiet; the remote's Comfort option sets the same bit and also the fan to low. Byte 4 bits `0x03` both set = Fast (the fan value in `20` is then 7, which `samsung_ac` calls Turbo). Each seen once, set with the remote while heating. Byte 11 always `03`. |
| `24` | 14 s | *Inferred:* byte 9 = relative humidity in % at the unit's own sensor. It keeps the water content of the air when only the temperature of the sensor changes: a unit read 38 at 24.4 °C before a cooling run and 46 at 21.6 °C half an hour after it (45 expected for the same air), and rose from 38 to 48 while the run cooled its sensor to 16 °C. A hygrometer showed 52 % in a room where the unit read 43 to 44 at 25.7 °C (the same air at 25.7 °C has about 44 %). So the number belongs to the temperature in `2f`, not to the room at large. Published as `Room humidity`. Byte 10 bit `0x10` was set while WindFree was on, like the bit in `23`. |
| `25` | 14 s | Byte 8 is `03` or `00`: `00` only on two units that were on without asking for heat during one start of the compressor, `03` on every unit in all later logs, also on units that were off. Unknown. |
| `2d` | 14 s | All zero. |
| `2f` | 14 s | *Inferred, checked against `20`:* 16-bit values in 0.1 °C: bytes 4-5 the unit's own working target (set temperature + 3 °C while heating, on every unit of both systems, switched on or off: set 26 gives 29.0; the set temperature itself while cooling; 40.0 while Fast was on), 6-7 room temperature, 8-9 pipe in, 10-11 pipe out. The room temperature is the air at the unit: on the multi split a unit that is switched off reads about 1.5 K more whenever another unit heats, because its own coil then warms up to 30 °C (see `f1`). |
| `40` | 14 s | *Inferred:* the capacity the unit asks of the outdoor unit. Byte 9 = capacity of the unit in its present mode in steps of about 0.117 kW (400 BTU/h, or 100 kcal/h): `1b` (27) heating and `15` (21) cooling on units rated 3.2 and 2.5 kW, `1e` (30) in both modes on a unit rated 3.5 kW, `0d` (13) cooling with WindFree. Byte 11: bit `0x40` always set; the low three bits are the level of the request, 0 while the unit asks nothing or gets nothing yet (it turns 7 or 5 about 15 s after the compressor starts). In heating, against the working target of `2f`: 7 while the room is below it (kept up to 0.4 K above it), and for the first five minutes after the unit is switched on whatever the temperature; 5 from the target to 1.5 K above it; 4 from 1.5 to 1.8 K above it; 0 from 1.8 K above, and 5 again once the room has fallen back to the target. One night gave about a hundred such cycles on the four units of the multi split (63 on one unit), every threshold within 0.2 K. In cooling 3 (seen with the room 2.3 K or more above the target, on both systems). The outdoor unit counts the whole capacity for 7 and 3, 11/16 of it for 5 and 9/16 for 4: 32, 22 and 18 in `f3` byte 5 for a 3.2 kW unit, and the sum for several units (44 for two at 5, 76 for one at 7 and two at 5, 128 for four at 7). Values 1, 2 and 6 were not seen. Bytes 4 and 8 always `20` and `60`. Published as `Capacity request`. |
| `ef` | 14 s | Constant `ff 09 de`, on both systems. |
| `1c` | 14 s | Pages, byte 4 = page 0 to 8, one page per message, so each page comes every two minutes. Page 5: bytes 5-6 fan speed in rpm. Page 2: bytes 5 to 7 a number that differs per unit (7232249, 7232382, 7232603 and 7232798 on the multi split, 7230646 on the single split). It is not the serial number on the label, which reads 0G8EPDCM300579H on the unit that sends 7230646; four units bought together have numbers within 550 of each other, so it may count boards or units at the factory. *Inferred:* page 2 bytes 9-10 = filter counter: 10000 on all four units while all four showed the filter alarm, 0 eight minutes after "filter reset" on the remote of one unit and 5 nineteen minutes after that (16 minutes after two more resets). Published as `Filter usage`, 10000 = 100 %. The counter rises by 5 for every 30 minutes that the unit is on, on both systems: on the single split through six hours without a miss (170, 175, 180 and so on), and on three units of the multi split after a filter reset (0 at the reset, then 5, 10, 15, 20 at 30-minute steps). So one count is 6 minutes, 10000 is 1000 hours of running, and 1 % of `Filter usage` is 10 hours. *Inferred:* pages 7 and 8 hold the last five error codes of the unit as decimal digits, newest first: page 7 bytes 5-6, 7-8 and 9-10, then page 8 bytes 5-6 and 10-11. A unit that read `0554 0554 0101 0101 0000` read `0554 0554 0554 0101 0101` after it stopped with E554. The multi split's units hold `0161`, `0559` and `0201`: E161 (mixed operation: a unit asks for the opposite mode), E559 (indoor unit stopped by an outdoor error) and E201 (communication tracking failed). Published as `Error history`. Page 1 (`01 93 4a 08 02 08`) and page 4 (`02 01 6a 20 08 25`) are the same on both indoor models and page 3 is the first half of the product option code (see [Identification](#identification)); pages 0 and 6 are zero. |
| `21` | 14 s | Pages, byte 7 = page `40` to `48`, bytes 8 to 11 the data, byte 4 always `03`. *Inferred:* pages `41` to `43` hold the product option code of the unit, ten bytes, followed by `0a 00`; page `40` is `93 4a 82 08` on both indoor models (see [Identification](#identification) for both). Page `45` bytes 8-9 = the error code while an error is active (see [Errors](#errors)), zero otherwise. Page `48` is `00 7e 00 00`, pages `44`, `46` and `47` are zero. |
| `28` | 14 s | Pages, byte 4 = page 0 to 3. *Inferred:* pages 0 and 1 carry three option codes of the unit in turn, five bytes on each page; byte 11 = 1, 2 or 3 says which code (see [Identification](#identification)). Page 2: byte 6 = rated cooling capacity and byte 8 = rated heating capacity in 0.1 kW (`19` and `20` on the 2.5/3.2 kW units, `23` and `23` on the 3.5/3.5 kW unit); bytes 9 to 11 `0e 0e 06` on both. Page 3: zero on the multi split's units, `4a 45 59 47` (the letters JEYG) on the single split's. |
| `54` | on a command | To `d0`: the unit's answer to a `b0` command of the controller, 33 to 51 ms after it, with the same eight data bytes (eight commands seen). |

## Outdoor unit to indoor units

The outdoor unit sends each of these every 5 s, alternating between two indoor addresses.

| Cmd | Content |
|-----|---------|
| `c0` | Decoded by `samsung_ac` for its log: 4 operation mode, 6 bit `0x80` four-way valve (on = heating) and bit `0x04` compressor, 8 outdoor temperature + 55, 10 discharge temperature + 55, 11 condenser temperature + 55. The component reads temperatures above 72 °C as Fahrenheit and prints negative ones as 250 and up; take the byte minus 55. *Inferred:* in byte 4, bit `0x80` = at least one indoor unit is switched on (it dropped for the seconds in which all four were off), bit `0x08` is always set and the two lowest bits say what the compressor does: 0 stopped, 1 cooling, 2 heating. So `08` everything off, `88` standby, `89` cooling, `8a` heating; the same on both systems. Byte 5 bit `0x10` = an error is active (see [Errors](#errors)). The four-way valve stays energised for about a minute after a stop in heating. |
| `c1` | 8 compressor sump temperature + 55; `ff` on a unit without this sensor (seen on a single split). |
| `c3` | *Inferred:* byte 7 = target speed of the outdoor fan in 10 rpm. `37`, `3e` and `41` (550, 620, 650) were each followed by the fan speed of `f0` settling within 10 rpm of it, `00` by the fan stopping. Other bytes zero. |
| `a5` | *Inferred:* bytes 8-9 = input power of the outdoor unit in W, averaged over the minute before: the value is renewed once a minute (at a second that changes from one day to the next) and read 2 W four seconds after a start, when the current already stood for 180 W. Seen: 0 while stopped, 382 and 488 at 20 Hz, about 1500 at 41 Hz, about 2900 at 68 Hz. It matches the mean current of `f3` over that minute times the mains voltage within a few percent from about 3 A up, and is lower at low load (see [Checked against a sub-meter](#checked-against-a-sub-meter)). Bytes 4 to 7 `ff`. |
| `f0` | Decoded by `samsung_ac`: 4 protection flags (bit `0x20` defrost), 5 to 7 order, target and current compressor frequency in Hz, 10 error code. *Inferred:* the order is what the control wants, the target what the inverter is told: the target follows the order step by step, and on the single split it leaves out a band (see [Single split](#single-split)). The error code has 16 bits, bytes 10-11 (see [Errors](#errors)). Byte 8 = outdoor fan speed in 10 rpm (ramps 0 to 650 at a start; the component keeps only its two lowest bits). Byte 9 bit `0x40` = four-way valve: it changed within 2 s of the valve bit in `c0` all six times. |
| `f1` | Four 16-bit expansion valve positions in steps, A to D. *Inferred:* valve A to D serve indoor address 00 to 03; 480 while initialising, 170 for a room that heats, 80 for an idle room. So an idle room is not shut off while another one heats: its pipes reach 30 °C and the room temperature it reports rises by about 1.5 K. |
| `f2` | Bytes 4-5: position of a fifth expansion valve (E) in steps: 480 at rest, 0 while the compressor runs. Board `cc` drives it (see below). The outdoor unit here has four ports. |
| `f3` | 4 maximum frequency in Hz, 5 total capacity request in 0.1 kW, 8 input current of the unit in 0.1 A, 9 DC link voltage in 2 V (see [Checked against a sub-meter](#checked-against-a-sub-meter) for both). A single split left byte 9 at 0 also while its compressor ran and sends the voltage in `f4`. The component's own power value is ten times too low. *Inferred:* the maximum frequency goes with the capacity that is asked in byte 5, about 16 Hz plus 13 Hz per kW: 39 to 41 Hz for 1.8 kW, 45 to 46 for 2.2 kW, 55 to 57 for 3.2 kW, 69 for 4.0 kW, 73 to 74 for 4.4 kW, and 90 from 6.2 kW up, while stopped and for the first minutes of a run; 60 with one unit cooling; the compressor slows down when it falls below the running frequency. Byte 5 is the sum of what the indoor units ask (see `40`). Byte 6 = stage: 1 stopped, 2 starting (from about 20 s before the start and for at least the first minute), 4 running normally. Byte 7 minus 55 is probably the discharge temperature the unit aims at: it changes with the compressor speed in steps (75 up to 34 Hz, 68 at 42 to 50 Hz, 73 at 59 to 74 Hz, 77 to 78 from 75 Hz), keeps its last value after a stop, and in the one run that was long enough the discharge temperature of `c0` climbed to 75 with this value at 77, at which point the expansion valves, still until then, began to move. Byte 10: the high nibble counts the ports 0 to 4 (A to E), the low nibble is a value for that port: 10 while it gets no refrigerant (always, on port E), 7 or 8 while its unit heats or cools (mostly 7 while `40` byte 11 of that unit is at 7, mostly 8 while it is at 5). Unknown. |
| `f5` | *Inferred:* the outdoor unit reads out its parameter memory: byte 4 = address, one higher every 2.5 s (all 256 in eleven minutes), byte 5 and byte 11 = the content of two tables at that address. Static: every address was seen many times over a day, always with the same content. Addresses `00` to `7f` differ almost entirely between the two outdoor units (5 of 256 bytes equal), `80` to `ff` are equal in 151 of 256 bytes, so the upper half looks like a block the two models share. The 80 and 170 steps that the multi split gives the valves of idle and heating rooms stand close together in its second table (`36`, `37` and `3b`). What the entries mean is not known. |
| `f8` | To the indoor units and to `f0`: five constant pages, byte 4 = page 1 to 5. Software codes with their dates (see [Identification](#identification)); page 5 holds the four bytes that board `cc` reports about itself in `19`. |
| `c2` | Constant `33 00 00 00 00 ff 00 00`. |
| `c5` | All zero. On a single split byte 6 counts the energy used (see [Single split](#single-split)); the bridge follows that counter only once it has seen it rise. |
| `ef` | Constant `2f 3f 0f 1f 0f 01 3f 00`; `2f 3b 01 1f 00 01 3f 00` on the single split. Byte 6 may hold one bit per indoor unit (`0f` with four, `01` with one). |
| `c6` | To `d0`: lets a registered controller send its commands (see [Controller](#controller-to-indoor-unit)). |
| `d1` | To `ad`: the controller addresses that are free (see [Controller](#controller-to-indoor-unit)). |

Message `8d` (power, used by `samsung_ac`) never appeared on this system.

## Board `cc`

A second board in the outdoor unit. `cc` and `c8` exchange `0f` to `12` and `15` to `1b` every 5 s.
The bridge publishes the pipe temperatures of `16` to `18`. All *inferred*:

| Cmd | From | Content |
|-----|------|---------|
| `12` | `cc` | Three 16-bit valve positions in steps: expansion valves C, D and E. The first two show the same numbers as C and D in `f1`, a few seconds earlier (52, 238, 425, 480 while valve C initialised); the third is the valve of `f2`. So this board drives those three valves; A and B are on the main board. `0x2000` is added to a value while that valve is initialised (closed, then reopened), one valve after the other. |
| `12` | `c8` | The positions the main board asks for, in the same order: 480 480 480 at rest, 80 80 0 while heating. About a minute after each stop it sends `ff` in all bytes for up to 47 s and then `21 e0` three times: 480 with the same `0x2000`, the order to initialise, which `cc` then carries out. |
| `16` | `cc` | Four 16-bit temperatures in 0.1 °C. |
| `17`, `18` | `cc` | Four more: `17` bytes 6 to 11 and `18` bytes 4-5 (`fe0c` = no sensor in the other places). Two temperatures per port: the main board repeats all eight in `0f` and `10` as pairs, one of `17`/`18` with one of `16`. While heating at full load the `16` values were 52 to 67 °C and the `17`/`18` values 42 to 46 °C, next to 44 to 47 °C on the indoor pipes, which fits the gas pipe (`16`) and the liquid pipe (`17`/`18`) of each port. Order, from the pairs and from the liquid pipe that fell fastest after one indoor unit stopped heating: port A = `18` bytes 4-5 with `16` bytes 10-11, B = `17` bytes 10-11 with `16` bytes 8-9, C = `17` bytes 8-9 with `16` bytes 6-7, D = `17` bytes 6-7 with `16` bytes 4-5. Ports A, B and D are backed by such an event (units 00, 01 and 03 stopped in turn, about 11 to 15 °C in 75 s), port C follows by elimination. With one room heating and the other valves at 80 steps all eight read within a few degrees of the indoor pipes, so short runs do not tell the ports apart. On the unit here the value in `16` bytes 10-11 (gas pipe of port A) is 7 to 10 K below the other three of `16` in every state: 2.0 against 8.5 to 9.2 °C after an hour and a half at rest (the four liquid pipes then read 9.7 to 10.8 °C, the outdoor air and the coil 4 °C, and nothing in a unit at rest is colder than the air), 19 against 27 to 29 °C in short runs, 46 against 55 to 59 °C at full load with four equal rooms heating. A thermistor with about 40 % more resistance than the other three would read just that at each of these temperatures, so it looks like a sensor of another kind or a faulty one, not a colder pipe; the main board repeats the same number in `0f`. |
| `0f`, `10` | `c8` | The eight temperatures above in whole degrees + 55, in bytes 5, 7, 9 and 11: `0f` = liquid A, gas A, liquid B, gas B; `10` = liquid C, gas C, liquid D, gas D. |
| `11` | `c8` | `00 37 00 37 00 00 00 00`: the layout of `0f` and `10` for a fifth port, with 0 °C (`37`) in the places of sensors that are not there. |
| `15` | `cc` | `00 00 00 00 fe 0c fe 0c`: the layout of `16` to `18` with two more empty sensor places. |
| `19` | `c8` | Two pages in turn, byte 4 = `40` or `41`. Page `40` byte 9 = the highest input current since the compressor started, in 0.1 A: it follows `f3` byte 8 upwards, keeps its value when the current falls (27 for a minute at 20 Hz while the current was 2.0 to 2.4 A, 28 through a dip from 2.7 to 2.3 A) and was never below the current. 0 while stopped. Page `41` is constant `41 00 00 01 00 00 fe 00`. |
| `19` | `cc` | Constant `00 03 00 00 82 10 8a 15`: the software code and date of this board (see [Identification](#identification)), which `f8` page 5 repeats. |
| `1b` | both | Constant: `10 b4 00 00 00 04 5c ac` from `c8`, `10 f0 00 00 00 00 00 b9` from `cc`. Unknown. |

## Single split

Seen on the second system (indoor unit at address `00`, outdoor unit `c8`): short logs through one
day, one log of two hours with two stops, one start and 90 minutes of heating at 30 to 81 Hz, and
one of twelve hours: thirteen minutes of cooling at 44 to 72 Hz, eleven hours of heating at 43 to
47 Hz, 37 minutes at up to 81 Hz, and a switch-off and switch-on. The messages above apply, with
these differences. All of it is inferred from those logs.

- No board `cc`, so no port temperatures, and no `a5`. The unit reports its energy in `c5` instead
  (below).
- `f3` byte 9 (voltage) stays 0; current and maximum frequency are as above. Byte 4 (maximum
  frequency) is 100 while stopped and at a start, and 80 while cooling (88 in its first two
  minutes); while heating it follows the outdoor temperature: 76 at 5 °C, 78 at 4 °C, 81 at 3 °C.
  Byte 5 is the
  capacity code of `40` byte 9 (`1e`) while the unit asks, else 0. Byte 6 (stage) is 0 stopped, 1
  from the request until about two minutes after the compressor started, 2 running; bit `0x20` is
  added while cooling (`22`) and bit `0x04` while an error is active (`06`).
- `f3` byte 7 follows the compressor frequency while it runs: 0.50 x Hz + 25 through 90 minutes of
  heating (436 messages, all but one within one unit of that line) and 0.53 x Hz + 23.5 through
  the night and morning after (3409 messages at 43 to 81 Hz, within half a unit on average), and
  0.5 x Hz + 21 to 22 in cooling. Adding the outdoor, coil or indoor pipe temperature to the fit
  changes nothing, and the value jumps with the speed, so it is computed, not measured. With the
  compressor stopped in heating it is 6 to 10 above the indoor pipe temperature and sinks with it
  (44 falling to 36 while the pipes cooled from 37 to 29 °C, 31 with the pipes at 25 °C). Probably the discharge temperature the unit aims at, here without the offset of 55 (see
  [Open questions](#open-questions)).
- The compressor never ran between 48 and 54 Hz. With the order in `f0` byte 5 at 48 to 52 the
  target and the speed stayed at 47 (1938 messages, nearly seven hours of one night: the order was
  48 with the room 0.5 K below the working target, 49 at 1.5 K below it and 50 to 52 at 3 to
  3.5 K below it, so the room cooled slowly while the unit stayed at 47 Hz); when the order
  reached 55 the speed went from 47 to 55 in one step, and orders up to 47 and from 55 up were
  followed exactly.
  The order is renewed every 62 s (every fifth message). `f4` byte 7 (below) behaves differently
  on the two sides of that band, so the compressor drive seems to change its way of working
  there.
- `f1` holds one valve: bytes 4-5 its position (480 at rest, 77 to 175 while heating, 234 to 241
  while cooling), byte 6 the compressor frequency in Hz (the same number as `f0` byte 7), byte 11
  `80`. Byte 8 was `00` before the first start of the day and `10` from that start in heating on,
  also through the stops. Bit `0x40` was added 1 min 53 s after the compressor started in cooling
  (`50`) and was still set twelve hours later, after a night of heating, a switch-off and a
  switch-on. Unknown.
- `c1` repeats the valve position in bytes 4-5; byte 6 is `60`, bytes 8 (sump temperature) and 11
  are `ff`. `c3` byte 9 is `10`.
- The four-way valve was released about two minutes after the compressor stopped in heating, at
  all four stops.

Messages of the outdoor unit that the multi split never sent, and two that it sends empty:

| Cmd | Content |
|---|---|
| `c5` | Byte 6 = the energy the unit has used since it was switched on, in steps of 0.1 kWh: the figure that the remote's Usage option puts on the display. Read at a noted time the display showed 4.5 with the byte at 45 (and 0.2 at 2 the day before). The count goes on through stops of the compressor and through a change from cooling to heating, and is back at 0 within 9 s of the unit being switched off or stopping with an error. It moves on a grid of 62 s: at a steady load the steps came 956 to 969 s or 1019 to 1031 s apart. Against the sub-meter it runs a little low, by about what the indoor unit and the electronics take (see [Checked against a sub-meter](#checked-against-a-sub-meter)). Byte 5 is `80` in two messages in a row, starting about 30 s after the unit is switched off (not after a stop of the compressor alone). A second day confirmed the step: 22 steps in six hours at a steady 2.3 A. The bridge sets its `Energy` to this counter at each step and lets its own power figure fill in between (`components/hvac_local/energy_counter.h`). |
| `8d` | To `00` and, every half second, to `f0`: the indoor unit's state back. Byte 4 = byte 8 of `20` (power and mode), byte 5 = fan (low three bits of `20` byte 7), bytes 7-8 = room temperature and bytes 9-10 = pipe out temperature, 16 bits in 0.1 °C: equal to `2f` in 521 messages, and zero while the unit is off and for up to two minutes after it is switched on. `samsung_ac` reads this message as power figures, which it does not hold here. |
| `f4` | Byte 6 = DC link voltage in 2 V: 318 to 336 V while stopped, 300 to 332 V while running, the same range and the same ratio to the mains voltage as `f3` byte 9 of the multi split. Byte 4 minus 55 is probably the temperature of the inverter heat sink (the service manual lists a heat sink sensor): 1 to 2 K above the outdoor temperature in all 40 readings taken after ten minutes or more at rest, 4 K above it through eleven hours of heating at 2.2 A, 7 to 8 K at 3 to 4.2 A (fan at 520 to 870 rpm), and climbing from 7 to 21 °C in thirteen minutes of cooling at up to 2.8 A, with the fan at no more than 340 rpm in air of 5 °C. Byte 7 is a current in whole amperes, most likely that of the compressor. From 55 Hz up it is steady and equal to the input current of `f3` in whole amperes (2 up to about 2.5 A, 3 from 2.7 to 3.3 A, 4 from 4.0 A, one or the other in between). At 47 Hz and below it swings between 0 and 4 around the same mean: 800, 557, 444, 496 and 848 times 0 to 4 in a night at 2.2 A, which is how a sine wave of 2.2 A around 2.0 A looks when it is read at arbitrary moments. The swing belongs to the rotation of the compressor, not to the mains: the pattern repeats at a rate that depends on the speed (every 7.6 messages at 43 Hz, 4.7 at 45 Hz, 3.7 at 46 Hz, 3.4 at 47 Hz) and kept in step with the message clock for over an hour at a time, which the mains frequency would not. Most likely the drive varies the current within each turn at low speed, to even out the torque that a rotary compressor asks for, and stops doing so above the band of 48 to 54 Hz that the unit leaves out. |
| `82` | Two pages in turn, byte 4 = 1 or 2. Page 1 bytes 5 and 6 = the frequency ordered from the compressor (`f0` byte 5); the two differed in two messages (36 and 60) just after the start sequence let the compressor speed up. Byte 9 was 0 until the unit stopped with E554 and `2a` from then on, also after the error was cleared: the low byte of 554 (see [Errors](#errors)). Page 2 zero. |
| `a9` | Byte 8: `00` while stopped and through a whole cooling run; in heating `01` from 20 s before the compressor starts, then 5 min 41 s after the start either `82` (two starts) or `02`, followed by `04` three minutes later and `84` a minute after that (one start). Bit `0x80` then stays through stops and restarts of the compressor until the unit is switched off. The low bits do not limit the speed, as one start had suggested: the compressor ran at 70 to 78 Hz with `01` and stayed at 47 Hz for eleven hours with `82`. Unknown. Byte 7 is `8f` in heating and at rest, `82` for the first 2 min 18 s after cooling is asked and `28` for the rest of the cooling run. |
| `80` | Byte 5 = stage, as `f3` byte 6 without the cooling bit. Byte 7 counts the steps of a start: `00` when the unit asks, `10`, `20`, `30` at 12 s intervals around the start of the compressor (one of them may be left out), `50` from two to five minutes later, and it keeps `50` after a stop. Byte 8 follows a stop: `02` from the stop for about a minute (the outdoor fan runs on; 13 s at the stop with an error), then `03`, and `05` about three minutes after the stop (2 min 54 s to 3 min 7 s after the `02` appeared, at five stops). `03` is probably the restart lock of the compressor: the three restarts that were wanted at once all began 27 s after the `05`, with byte 7 back at `00` in the same message as the `05`. Byte 9 is `01` for the first 3 min 20 s after cooling is asked and, after one message with `00`, `20` from then on, until the unit is switched off, also through eleven hours of heating that followed: it marks the check described under `8f`, not the mode. |
| `c2` | Byte 11 is `10`, then `20`, for 12 s each around the start of the compressor (the same steps as `80` byte 7), else `00`. Byte 8 bit `0x80` = an error is active. Byte 4 `60` (`33` on the multi split), byte 9 `00` (`ff` there). |
| `f5` | The parameter readout of the multi split (byte 4 address, bytes 5 and 11 content) with more in it: bytes 6 to 9 constant `64 50 55 36`, byte 10 = highest input current since the compressor started, in 0.1 A (it followed `f3` byte 8 upwards, kept 20 while the current fell to 10, was never below the current and went to 0 at the stop), like `19` byte 9 of the multi split. |
| `88` | The error that is active: bytes 5-6 the code, byte 7 the address of the unit that raised it (see [Errors](#errors)). All zero otherwise. |
| `8f` | All zero until the unit cools for the first time after it is switched on. Then three 16-bit temperatures in 0.1 °C, a snapshot of the indoor unit: bytes 5-6 the pipe temperature (`2f` bytes 8-9) and bytes 9-10 the room temperature at the moment cooling was asked (250 and 244, with `2f` showing 25.0 and 24.4), and bytes 7-8 the pipe temperature 3 min 20 s later (`ffff` until then, then 103 with `2f` at 10.2 to 10.3). The numbers then stay, for the twelve hours that were logged, through a change to heating, a switch-off and a switch-on. This reads like a test of whether the coil gets cold after a start, which would be how the unit finds a lack of refrigerant (E554, "gas leak error" in the service manual); `80` byte 9 marks the same 3 min 20 s. Seen at one start of cooling. Nothing of the kind shows at a start in heating. |
| `db` | Only when the unit is switched off: the indoor unit sends pages 1, 1, 2 and 3 within a second (byte 4 = page, byte 6 `04`), the outdoor unit answers once with page 1, all zero. Page 3 bytes 7-8 were `8b 2c`, `2a 5c` and `18 8b` at three switch-offs in a row, after sessions of 35 minutes, 93 minutes and 13 hours. Read low byte first that is 11403, 23594 and 35608: 12191 and 12014 more each time, whatever the session was like, so it is a counter that moves on by about 12100 per switch-off rather than a figure of the session. Unknown. |
| `e6` | Two constant pages, `01 01 93 1a 17 11 06` and `02 03 72 3c 17 11 17`: two software codes with their dates (see [Identification](#identification)). |
| `c9` | Pages 0 and 1 in the layout of the indoor unit's `28`: its product option code and its second option code, in turn. |

The indoor unit's `25` behaves differently here: byte 8 is `03` for 25 s, starting about 10 s
after the unit is switched off (not after a stop of the compressor with the unit left on), and
byte 4 turns `01` a little under six minutes after the unit is switched off, until it is switched
on again. Unknown.

Checked the other way round against a two-hour log of the multi split (127 255 messages, four
indoor units, mostly stopped, with 14 minutes of heating at up to 2.8 kW at the end):

- `80`, `82`, `88`, `8d`, `8f`, `a9`, `c9`, `e6`, `f4` and `db` do not occur once.
- `c5` is all zero in all 5594 messages, through the heating run too, in which the unit used
  0.3 kWh. The remote's Usage option shows hours on that system, not kWh.
- `c2` never changes: `33 00 00 00 00 ff 00 00`, also at the start of the compressor.
- `f5` bytes 6 to 10 are zero: 256 addresses in turn with content in bytes 5 and 11 only.
- `25` byte 8 is `03` in 1955 of 1960 messages and `00` in the other five, so it does not mark the
  25 s after a stop there.

So the start steps, the stop steps and the counter of `db` are known from the single split only.

## Identification

*Inferred*, apart from the product option code, which the service manual confirms.

- **Option codes** (`28` pages 0 and 1, `21` pages `41` to `43`, `1c` page 3, and `c9` of the
  single split's outdoor unit). A Samsung option code has 24 digits in four groups that begin with
  0, 1, 2 and 3. The bus leaves those four digits out and packs the other twenty into ten bytes,
  two digits to a byte, the low nibble first. `11 0c 75 ae 92` `17 29 70 51 4d` is
  011C05-17EA29-271920-3715D4, the product option code that the
  [service manual](https://manualmachine.com/samsung/ar18rxwxcwkxeu/24088935-service-manual)
  (section 3-3) lists for the AR09RXWXCWK. The AR12 unit sends 011805-15EA6B-272323-3717D4; the
  manual has 011C05 as the first group for that model, the other three groups are the same.
  `28` sends three codes in turn (byte 11 = 1, 2, 3): the product option code, and two more that
  are `ff` (never written) on the four units of the multi split and
  020000-100000-200001-300079 and 035947-104A45-200000-300001 on the single split's unit. Codes
  that begin with 02 are installation options in Samsung's manuals.
- **Rated capacity**: `28` page 2 (see the table above).
- **Software codes and dates.** `e6` of the single split's outdoor unit holds, twice, a type, a
  two-byte code and three bytes that read as a date: `01` `93 1a` `17 11 06` and `03` `72 3c`
  `17 11 17`. Its `f8` holds the same two dates packed into two bytes, the last digit of the year
  and the month in the first and the day in the second: `7b 06` (page 1, after the code `78 b0`)
  and `7b 17` (page 3, after `e8 b2`, and again at the end of page 2). Read the same way, `f8` of
  the multi split says 2019-03-14 (`93 14`, page 1), 2019-01-03 (`91 03`, pages 2 and 3) and
  2018-10-15 (`8a 15`, page 5, after the code `82 10`: the bytes that board `cc` sends in `19`).
  None of these is later than 2019, the year on both nameplates, and every month and day exists,
  which is why they are taken for dates. The indoor units have the same shapes: `1c` page 1
  (`01` `93 4a` `08 02 08`) and `21` page `40` (`93 4a` `82 08`, the packed form of the same) and
  `1c` page 4 (`02` `01 6a` `20 08 25`). There the reading is less sure: 2008 or 2018 for the first
  and 2020 for the second, a year after the outdoor units were made.
- **A number per indoor unit**: `1c` page 2 bytes 5 to 7 (see the table above).

## Errors

*Inferred* from one stop of the single split with E554 on its display. The service manual calls
E554 "gas leak error" and shows it on the indoor display together with E422, "EEV or valve close
error". These fields were set in the log taken a moment after the stop and clear again in the next
one, 26 minutes later, with the unit switched off:

| Where | What |
|---|---|
| `f0` bytes 10-11 | `02 2a` = 554: the code as a 16-bit number. `samsung_ac` reads byte 10 only and showed 2. |
| `88` | Bytes 5-6 `02 2a`, byte 7 `c8`, the address of the outdoor unit. |
| `21` page `45` (from the indoor unit) | Bytes 8-9 `02 2a`. |
| `c0` byte 5 | Bit `0x10`. |
| `c2` byte 8 | Bit `0x80`. |
| `80` byte 5 and `f3` byte 6 | `06`: the stage with bit `0x04`. |
| `82` page 1 byte 9 | `2a`, the low byte of the code. It stayed after the error was cleared, to the end of the logs four hours later. |
| `1c` pages 7 and 8 | The code enters the history as `05 54`, in decimal digits. |

## Checked against a sub-meter

Both systems run behind one MID sub-meter (it shows W, VA, var, A, V and the power factor, and
counts energy in steps of 0.1 kWh). On 2026-12-23 it was photographed 19 times in two hours while
the bus was logged: the single split heating alone at 340 to 1040 W, then the multi split alone,
rising to 2.8 kW. In the night after, both systems heated for 11 h 40 min between two readings of
its counter, and three more readings followed in the morning. The mains voltage was 240.6 to
245.5 V at the readings, so nothing below is tested far from that.

- **DC link voltage** (`f3` byte 9, `f4` byte 6): 1.35 times the mains voltage while the compressor
  is stopped (322 to 330 V on both units) and about 1.30 times while it runs. Running, single
  readings scatter by 3 % either way (302 to 324 V), so they have to be averaged. While the multi
  split drew 11 to 12 A, the DC link of the stopped single split next to it fell from 326 to 318 to
  320 V: it follows the voltage at the unit. The bridge estimates the mains voltage this way,
  averaged over five minutes; replayed over the logs of the first day the estimate stayed within
  0.5 % of the meter, and it read 242 and 244 to 245 V where the meter showed 241.9 and 244.9 to
  245.5 V the day after. On the single split the DC link keeps the same ratio from 2 to 4 A.
- **Current** (`f3` byte 8): equal to the meter within about 0.1 A at sixteen readings from 2.7
  to 11.4 A, on both units, alone and together (3.6 to 3.7 A and 3.9 A on the bus with 7.54 A on
  the meter).
- **Low load.** Twice, with the single split at 44 and 45 Hz, the bus said 1.9 and 2.1 A where the
  meter showed 1.41 and 1.59 A at a power factor of 0.99. The likely reason is that the unit does
  not correct its power factor at low load and the meter's current leaves the harmonics out: its VA
  is always the root of W² + var², and its reactive power fell from 125 var (both units at rest)
  to 26 to 39 var in exactly these two readings and was back at 104 to 112 var at higher load,
  which is what a rectifier without correction does. Then the bus current is the true one and the
  power factor was 0.74 and 0.76. The unit's own energy counter agrees: through eleven hours at a
  steady 2.2 A (43 to 47 Hz) it advanced by 0.1 kWh every 16 to 17 minutes, 0.68 of current times
  voltage (0.65 to 0.75 for single steps, which move on a grid of 62 s). The day after, through six
  hours at a steady 2.3 A and 47 Hz, it was 0.66 (22 steps, 0.63 to 0.71 for single ones), where
  another user's unit gave 0.80 at that current: the estimate from the current, with 0.77 there,
  ran 15 % above this unit's counter, which is why `Energy` follows the counter. The multi split fits:
  `a5` was 0.76 to 0.87 of current times voltage in the five minutes it spent near 2.5 A, 1.01 at
  3.5 to 4.5 A and 1.02 to 1.04 from 6 to 11 A; in one start its current fell from 2.7 to 2.3 A
  while the compressor sped up and the DC link rose by 5 V at that moment. Not confirmed with a
  true RMS meter.
- **Power without `a5`.** Current times mains voltage was within 2.5 % of the meter from 3.0 to
  4.3 A (eleven readings on the first day, two on the second). The bridge multiplies by 0.72 up to 2.2 A and by a factor that rises to 1 at 2.8 A.
  Where between those the correction really sets in was not measured here: the only run at 2.0 to
  2.8 A lasted thirteen minutes and allows anything from 0.75 to 1. Another user's single split
  gave 0.80 at a steady 2.3 A against a whole-house meter (441 W for 554 VA), which is why the
  line starts at 2.2 A (it gives 0.77 there). Replayed over the logs, this
  estimate counts 4.60 kWh for the single split in the night (its own counter: 4.37 kWh; the
  factor 0.75 up to 2.0 A that the bridge used before: 5.33 kWh) and 1.16 kWh for the test of the
  first day (meter: 1.2 kWh for both systems).
- **`a5`** lags by up to a minute, so it cannot be compared with single meter readings while the
  load changes. Over a run of the multi split alone the bridge counted 0.35 kWh from it and the
  meter 0.3 kWh.
- **A night of both systems.** The meter counted 11.1 kWh in 11 h 40 min. `a5` of the multi split
  adds up to 6.38 kWh and the single split's own counter to 4.37 kWh, together 10.75 kWh. The
  0.35 kWh that are missing are 30 W through the night, about what the meter shows with both
  systems at rest: the indoor units and the electronics, which neither figure includes. With the
  bridge's estimate in place of the counter the sum is 10.96 kWh, 1 % below the meter; a second
  reading eleven minutes later gave 11.26 against 11.4 kWh.
- **`c5` of the single split** (energy in 0.1 kWh): the remote showed 4.5 with the byte at 45, and
  0.2 with the byte at 2 the day before. On the first day, when the meter had counted 1.0 kWh
  since the unit was switched on, 0.04 kWh of it for both systems at rest, the byte had turned 9
  two minutes before; at 1.2 kWh it had stood at 10 for eight minutes. From 3.3 to 4.1 A the
  counter gave 0.94 of current times voltage over three steps (each uncertain by a minute in
  seven), where the meter gave 0.98 to 1.02. So it counts some tens of watts less than the meter
  sees, at any load: the outdoor unit alone, it seems.
- **At rest** the meter shows 23 to 31 W, 0.5 A and a power factor of 0.2 for both systems
  together, while both units report no current and no power.

## Controller to indoor unit

The outdoor unit sends `d1` to `ad` every 0.6 s. *Inferred:* byte 4 has one bit for each
controller address that is still free, `d0` in bit 0: it was `ff` in a log taken before the bridge
had registered and `fe` in every log since. Once a controller is registered the outdoor unit polls
it with `c6` to `d0` at the same rate (bytes 4 to 6 `01 00 04`, byte 7 = the number of indoor
units, 4 and 1 on the two systems), and the controller may answer with a command.

`samsung_ac` sends `b0` from `d0`: 4 swing, 5 room temperature, 6 set temperature (bits 4 to 0)
and fan (bits 7 to 5), 7 mode, 8 power, 9 `21`. The indoor unit answers with `54` (see above).

Not found on the bus:

- **Display light, beep, auto clean and Single user.** Toggling them with the remote changed nothing in any message (Single user: one short log).
- **Usage on a multi split.** There the remote's Usage option shows the hours a unit has run since
  it was switched on (0.4, then 0.5). Pressing it changed nothing on the bus, and no message counts
  that way. On a single split it shows kWh, and that number is on the bus (`c5`).
- **A command for WindFree, Quiet or Sleep.** The state is visible (`23`), a command to set it is
  not known. What is known, and which guesses are left, is in the next section.

Pressing any button on the infrared remote makes the unit take over the remote's whole state (set
temperature, fan, mode), so a remote can undo changes made over the bus.

### Looking for a command for WindFree, Quiet and Sleep

- **Where `b0` comes from.** *Inferred:* the first version of the encoder in `samsung_ac` reads
  like decompiled code of Samsung's service program (S-NET Pro), and comments in that file refer
  to how that program behaves. It sets the set temperature, fan, mode, power and the lock of the
  remote, writes `1f` to byte 4, `04` to byte 5 and `21` to byte 9, and leaves bytes 10 and 11
  zero. The room temperature in byte 5 and the swing codes in byte 4 were added later.
- **`b0` has the layout of `a0`**, the command of wired remotes on the F3/F4 bus, described in
  the project linked at the top and in
  [zegelin/samsung-hvac-mtqq](https://github.com/zegelin/samsung-hvac-mtqq): byte 4 swing in bits
  4 to 0 and Sleep in bit `0x20`; byte 6 fan and set temperature; byte 7 mode in bits 2 to 0,
  humidifier `0x10`, filter reset `0x20`, S-Plasma ion `0x40`; byte 8 power; byte 10 blade
  position in bits 3 to 0 with bit `0x10` to apply it, and Quiet in bit `0x20`. Swing set from
  Home Assistant works on the units here, so the indoor unit reads at least that field of `b0`
  the way `a0` has it. Whether it reads the Sleep, Quiet and filter reset bits is untested.
- **The numbers are those of the infrared remote** (`ir_Samsung.h` and `ir_Samsung.cpp` of
  [IRremoteESP8266](https://github.com/crankyoldgit/IRremoteESP8266)): fan 0, 2, 4, 5 and 7; mode
  0 to 4 in the command; swing 2, 3, 4 and 7, the low three bits of `1a`, `1b`, `1c` and `1f`.
  The remote sends Fast as 3 in a field of three bits, and Fast is 3 in the low bits of `23`
  byte 4. It sends WindFree as 5 in that field, with fan auto and swing off, but `23` shows
  WindFree as bit `0x10`.
- **WindFree was on only while cooling** in the three tests here (Quiet and Fast were set while
  heating), and the fan field of `20` read 2 (low) for as long as it was on, whatever the fan was
  before and after.
- **Tried by others** (issue 384 of the upstream project, a unit of the AR09RXPX family, sent
  with mode cooling, fan auto and swing off): `b0` with `10` instead of `21` in byte 9, and `b0`
  with `10` in both bytes 10 and 11. As reported there, the unit answered both with `54` and
  WindFree stayed off.

What is left to try, each a normal `b0` with one change:

| Change | Reason | What would show it |
|---|---|---|
| Byte 10 = `20` | Quiet in `a0`, and the bit that `23` shows for Quiet | `23` byte 4 = `20` |
| Byte 4 = `3f` | Sleep in `a0` | Not known: Sleep was never set with the remote in a log |
| Byte 10 = `10`, byte 11 zero | The bit that `23` and `24` show for WindFree; in issue 384 it went together with byte 11 | `23` byte 4 = `10` and `24` byte 10 = `10` |
| Byte 10 = `05` | WindFree in the remote's field of three bits | The same |
| One unused bit at a time: `40`, `80` in byte 4; `08`, `80` in byte 7; `02`, `04`, `08`, `40`, `80` on top of `21` in byte 9; `40`, `80` in byte 10; any but `10` in byte 11 | None | The same |

A test that sends nothing new comes before these: set Quiet with the remote, then change the set
temperature from the controller. If that normal `b0`, with zero in byte 10, clears Quiet, the
unit takes these bits from `b0`.

Other command codes are not on the list. The wired-remote family has commands that write the
unit's EEPROM (`60` and `61`, as the second project above notes), so trying codes blindly can do
damage.

## Open questions

Every message that either system sent in a day of short logs and in the twelve hours of the night
after is in the tables above (about 1.4 million messages); the night brought no message and no
page that the day had not shown. No defrost happened in either, at 3 to 8 °C outside, although the
coil of the multi split went down to -9 °C in each of its short runs (that of the single split
stayed within a degree of the air). So what a defrost looks like is still to be seen; `f0` byte 4
was zero throughout.

Guesses, and what would settle each:

| What | Guess | What would settle it |
|---|---|---|
| `f3` byte 7 | The discharge temperature the unit aims at (multi split: minus 55) | Long runs: the discharge temperature should settle near it, and the valve should close while it is below and open while it is above. On the single split the discharge temperature stayed 22 to 33 K below it at every speed from 43 to 81 Hz, through a night, with the valve at its smallest opening (77 steps), but that unit is suspected of a fault, so this proves nothing yet. |
| `f4` byte 4 | Heat sink temperature + 55 | A defrost or a hot day: it should rise when the fan stops under load. |
| `f4` byte 7 | Compressor current in A, swinging with the rotation up to 47 Hz | A clamp meter on a compressor lead. |
| 48 to 54 Hz, single split | A band the drive leaves out (a change in its way of working, or a resonance) | Another unit of that model: the same band? |
| `c5` byte 6, single split | Energy in 0.1 kWh, as shown by Usage (read twice) | Open: what it does through a defrost, and whether it is the outdoor unit alone. |
| `40` byte 11, values 1, 2 and 6 | Levels of cooling near the target | Thermostat cycles in cooling. |
| `8f` and `80` byte 9 | A check after the first start of cooling: does the coil get cold in 3 min 20 s | A second start of cooling at other temperatures; a unit that fails the check. |
| `a9` byte 7 | A constant per mode (`8f` heating, `28` cooling) | Other modes: dry, fan, auto. |
| `a9` byte 8 | Steps of the first run in heating after the unit is switched on | Not known what to look for. |
| `f1` byte 8 bit `0x40`, single split | Set once the unit has cooled | A power cycle. |
| `82` page 1 byte 9 | Low byte of the last error since power-up | A power cycle: does it return to 0? |
| `db` page 3 bytes 7-8 | A counter that moves on by about 12100 per switch-off | Several switch-offs in a row, and one after a power cycle. |
| `24` byte 9 | Relative humidity at the unit's sensor | A hygrometer at the intake of the unit for a day. |
| `1c` page 2 bytes 5 to 7 | A number of the unit or its board; not the serial number on the label | Labels and boards of more units. |
| `1c` pages 1 and 4, `21` page `40` | Software code and date | Not known; the label has no date to compare with. |
| `28` codes 2 and 3 | Installation option codes | Entering an option code with the remote. |
| `16` bytes 10-11 on the unit here | A sensor that reads 7 to 10 K low | Its resistance against that of the other three, with the unit cold. |
| `ef` from the outdoor unit, byte 6 | One bit per indoor unit | A system with two or three indoor units. |
| `19` page `41` byte 10 (`fe`) | The mask of `d1` | A log taken with no controller registered. |
| `f3` byte 10, low nibble | A set point per port | Not known what to look for. |
| `25` bytes 4 and 8 | Markers of the indoor unit after it is switched off | Not known what to look for. |

Not understood, and constant in every log: the content of the `f5` tables; `c2` bytes 4 and 9;
`c1` byte 6 and `c3` byte 9 of the single split; `40` bytes 4 and 8; `23` byte 11; `21` page `48`;
`28` page 2 bytes 9 to 11 and page 3; `ef` in both directions; `1b`; `c6` bytes 4 to 6; `f1` byte
11 and `f5` bytes 6 to 9 of the single split; the bytes around the codes and dates in `f8`.
