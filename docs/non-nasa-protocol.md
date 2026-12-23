# Non-NASA protocol notes

What is known about the older Samsung F1/F2 protocol ("non-NASA"), beyond what the `samsung_ac`
component decodes. Samsung does not document it. Everything marked *inferred* was worked out from
bus logs of two systems made in 2019, heating and cooling, in December 2026:

- a multi split: an AJ080RCJ4EG outdoor unit with four AR09RXWXCWKNEU indoor units,
- a single split: an AR12RXWXCWKNEU indoor unit on an AR12RXWXCWKX outdoor unit. Most tables below
  describe the multi split; [Single split](#single-split) says what differs.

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
| `24` | 14 s | Byte 9 drifts slowly between 39 and 51, falls while the room warms up and rises while it cools down. Possibly relative humidity in %: 43 to 44 on a unit at 25.7 °C in a room where a hygrometer showed 52 % (the same air at 25.7 °C has about 44 %), but idle warm units read higher than that would explain. Not confirmed; published as `Room humidity`. Byte 10 bit `0x10` was set while WindFree was on, like the bit in `23`. |
| `25` | 14 s | Byte 8 is `03` or `00`: `00` only on two units that were on without asking for heat during one start of the compressor, `03` on every unit in all later logs, also on units that were off. Unknown. |
| `2d` | 14 s | All zero. |
| `2f` | 14 s | *Inferred, checked against `20`:* 16-bit values in 0.1 °C: bytes 4-5 the unit's own working target (set temperature + 3 °C while heating: set 26 gives 29.0; 40.0 while Fast was on), 6-7 room temperature, 8-9 pipe in, 10-11 pipe out. |
| `40` | 14 s | *Inferred:* the capacity the unit asks of the outdoor unit. Byte 9 = capacity of the unit in its present mode in steps of about 0.117 kW (400 BTU/h, or 100 kcal/h): `1b` (27) heating and `15` (21) cooling on units rated 3.2 and 2.5 kW, `1e` (30) in both modes on a unit rated 3.5 kW, `0d` (13) cooling with WindFree. Byte 11: bit `0x40` always set; the low three bits are 0 while the unit gets nothing (also while it asks but the compressor has not started), 7 from about 15 s after a start in heating, 5 once the room is at the working target or up to 1.4 K above it, 4 a little further up (seen at 1.4 and 1.7 K), 0 from about 2 K above. In cooling they are 3 (seen with the room 2.4 K or more above the target, on both systems). So this may be a field of bits (`0x04` heating, the two lowest how far the room is from the target) rather than one level. The total in `f3` followed: 3.2 kW with one unit at 7 or 5, 6.4 kW with two at 7, 1.8 kW (9/16) with one at 4, 2.5 kW for one unit cooling. Values 1, 2 and 6 were not seen. Bytes 4 and 8 always `20` and `60`. Published as `Capacity request`. |
| `ef` | 14 s | Constant `ff 09 de`, on both systems. |
| `1c` | 14 s | Pages, byte 4 = page 0 to 8, one page per message, so each page comes every two minutes. Page 5: bytes 5-6 fan speed in rpm. Page 2: bytes 5 to 7 a number that differs per unit (7232249, 7232382, 7232603 and 7232798 on the multi split, 7230646 on the single split: serial numbers?). *Inferred:* page 2 bytes 9-10 = filter counter: 10000 on all four units while all four showed the filter alarm, 0 eight minutes after "filter reset" on the remote of one unit and 5 nineteen minutes after that (16 minutes after two more resets). Published as `Filter usage`, 10000 = 100 %; On a single split the counter rose by 5 every 30 minutes while the unit was on (four times in a row), so one count is 6 minutes and 10000 is 1000 hours. *Inferred:* pages 7 and 8 hold the last five error codes of the unit as decimal digits, newest first: page 7 bytes 5-6, 7-8 and 9-10, then page 8 bytes 5-6 and 10-11. A unit that read `0554 0554 0101 0101 0000` read `0554 0554 0554 0101 0101` after it stopped with E554. The multi split's units hold `0161`, `0559` and `0201`: E161 (mixed operation: a unit asks for the opposite mode), E559 (indoor unit stopped by an outdoor error) and E201 (communication tracking failed). Published as `Error history`. Page 1 (`01 93 4a 08 02 08`) and page 4 (`02 01 6a 20 08 25`) are the same on both indoor models and page 3 is the first half of the product option code (see [Identification](#identification)); pages 0 and 6 are zero. |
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
| `f0` | Decoded by `samsung_ac`: 4 protection flags (bit `0x20` defrost), 5 to 7 order, target and current compressor frequency in Hz, 10 error code. *Inferred:* the error code has 16 bits, bytes 10-11 (see [Errors](#errors)). Byte 8 = outdoor fan speed in 10 rpm (ramps 0 to 650 at a start; the component keeps only its two lowest bits). Byte 9 bit `0x40` = four-way valve: it changed within 2 s of the valve bit in `c0` all six times. |
| `f1` | Four 16-bit expansion valve positions in steps, A to D. *Inferred:* valve A to D serve indoor address 00 to 03; 480 while initialising, 170 for a room that heats, 80 for an idle room. |
| `f2` | Bytes 4-5: position of a fifth expansion valve (E) in steps: 480 at rest, 0 while the compressor runs. Board `cc` drives it (see below). The outdoor unit here has four ports. |
| `f3` | 4 maximum frequency in Hz, 5 total capacity request in 0.1 kW, 8 input current of the unit in 0.1 A, 9 DC link voltage in 2 V (see [Checked against a sub-meter](#checked-against-a-sub-meter) for both). A single split left byte 9 at 0 also while its compressor ran and sends the voltage in `f4`. The component's own power value is ten times too low. *Inferred:* the maximum frequency is a moving limit: 90 while stopped, 60 with one unit cooling, between 38 and 57 with one unit heating, and the compressor slowed down when it fell below the running frequency. Byte 6 = stage: 1 stopped, 2 starting (from about 20 s before the start and for at least the first minute), 4 running normally. Byte 7 minus 55 is probably the discharge temperature the unit aims at: it changes with the compressor speed in steps (75 up to 34 Hz, 68 at 42 to 50 Hz, 73 at 59 to 74 Hz, 77 to 78 from 75 Hz), keeps its last value after a stop, and in the one run that was long enough the discharge temperature of `c0` climbed to 75 with this value at 77, at which point the expansion valves, still until then, began to move. Byte 10: the high nibble counts the ports 0 to 4 (A to E), the low nibble is a value for that port: 10 while it gets no refrigerant (always, on port E), 7 or 8 while its unit heats or cools (mostly 7 while `40` byte 11 of that unit is at 7, mostly 8 while it is at 5). Unknown. |
| `f5` | *Inferred:* the outdoor unit reads out its parameter memory: byte 4 = address, one higher every 2.5 s (all 256 in eleven minutes), byte 5 and byte 11 = the content of two tables at that address. Static: every address was seen many times over a day, always with the same content. Addresses `00` to `7f` differ almost entirely between the two outdoor units (5 of 256 bytes equal), `80` to `ff` are equal in 151 of 256 bytes, so the upper half looks like a block the two models share. The 80 and 170 steps that the multi split gives the valves of idle and heating rooms stand close together in its second table (`36`, `37` and `3b`). What the entries mean is not known. |
| `f8` | To the indoor units and to `f0`: five constant pages, byte 4 = page 1 to 5. Software codes with their dates (see [Identification](#identification)); page 5 holds the four bytes that board `cc` reports about itself in `19`. |
| `c2` | Constant `33 00 00 00 00 ff 00 00`. |
| `c5` | All zero. On a single split byte 6 counts the energy used (see [Single split](#single-split)). |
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
| `17`, `18` | `cc` | Four more: `17` bytes 6 to 11 and `18` bytes 4-5 (`fe0c` = no sensor in the other places). Two temperatures per port: the main board repeats all eight in `0f` and `10` as pairs, one of `17`/`18` with one of `16`. While heating at full load the `16` values were 52 to 67 °C and the `17`/`18` values 42 to 46 °C, next to 44 to 47 °C on the indoor pipes, which fits the gas pipe (`16`) and the liquid pipe (`17`/`18`) of each port. Order, from the pairs and from the liquid pipe that fell fastest after one indoor unit stopped heating: port A = `18` bytes 4-5 with `16` bytes 10-11, B = `17` bytes 10-11 with `16` bytes 8-9, C = `17` bytes 8-9 with `16` bytes 6-7, D = `17` bytes 6-7 with `16` bytes 4-5. Ports A, B and D are backed by such an event (units 00, 01 and 03 stopped in turn, about 11 to 15 °C in 75 s), port C follows by elimination. |
| `0f`, `10` | `c8` | The eight temperatures above in whole degrees + 55, in bytes 5, 7, 9 and 11: `0f` = liquid A, gas A, liquid B, gas B; `10` = liquid C, gas C, liquid D, gas D. |
| `11` | `c8` | `00 37 00 37 00 00 00 00`: the layout of `0f` and `10` for a fifth port, with 0 °C (`37`) in the places of sensors that are not there. |
| `15` | `cc` | `00 00 00 00 fe 0c fe 0c`: the layout of `16` to `18` with two more empty sensor places. |
| `19` | `c8` | Two pages in turn, byte 4 = `40` or `41`. Page `40` byte 9 = the highest input current since the compressor started, in 0.1 A: it follows `f3` byte 8 upwards, keeps its value when the current falls (27 for a minute at 20 Hz while the current was 2.0 to 2.4 A, 28 through a dip from 2.7 to 2.3 A) and was never below the current. 0 while stopped. Page `41` is constant `41 00 00 01 00 00 fe 00`. |
| `19` | `cc` | Constant `00 03 00 00 82 10 8a 15`: the software code and date of this board (see [Identification](#identification)), which `f8` page 5 repeats. |
| `1b` | both | Constant: `10 b4 00 00 00 04 5c ac` from `c8`, `10 f0 00 00 00 00 00 b9` from `cc`. Unknown. |

## Single split

Seen on the second system (indoor unit at address `00`, outdoor unit `c8`): short logs through one
day, one log of two hours with two stops, one start and 90 minutes of heating at 30 to 81 Hz, and
seven minutes of cooling at 58 to 69 Hz. The messages above apply, with these differences. All of
it is inferred from those logs.

- No board `cc`, so no port temperatures, and no `a5`. The unit reports its energy in `c5` instead
  (below).
- `f3` byte 9 (voltage) stays 0; current and maximum frequency are as above. Byte 4 (maximum
  frequency) is 100 while stopped, 76 to 88 while heating and 80 while cooling. Byte 5 is the
  capacity code of `40` byte 9 (`1e`) while the unit asks, else 0. Byte 6 (stage) is 0 stopped, 1
  from the request until about two minutes after the compressor started, 2 running; bit `0x20` is
  added while cooling (`22`) and bit `0x04` while an error is active (`06`).
- `f3` byte 7 follows the compressor frequency while it runs: 0.50 x Hz + 25 through 90 minutes of
  heating (436 messages, all but one within one unit of that line, whatever the temperatures
  did) and 0.49 x Hz + 22 in cooling. After a stop it falls to between 27 and 36 and stays there;
  it was 25 in the first log of the day, before the first start. Probably the discharge
  temperature the unit aims at, here without the offset of 55 (see
  [Open questions](#open-questions)).
- `f1` holds one valve: bytes 4-5 its position (480 at rest, 77 to 175 while heating, 234 to 241
  while cooling), byte 6 the compressor frequency in Hz (the same number as `f0` byte 7), byte 11
  `80`. Byte 8 was `00` before the first start of the day, `10` from that start in heating on,
  also through the stops, and `50` while cooling.
- `c1` repeats the valve position in bytes 4-5; byte 6 is `60`, bytes 8 (sump temperature) and 11
  are `ff`. `c3` byte 9 is `10`.
- The four-way valve was released about two minutes after the compressor stopped, both times.

Messages of the outdoor unit that the multi split never sent, and two that it sends empty:

| Cmd | Content |
|---|---|
| `c5` | Byte 6 = the energy the unit has used since the compressor started, in steps of 0.1 kWh: the figure that the remote's Usage option puts on the display (it showed 0.2 within a few minutes of this byte reading 2). Nine steps in a row took 100.9 Wh each by the bridge's own estimate (between 91 and 105 Wh), and the sub-meter kept pace within its 0.1 kWh resolution (see [Checked against a sub-meter](#checked-against-a-sub-meter)). The first step of a run comes late: 124 Wh by the estimate, 15 minutes after the start. The byte goes back to 0 within 15 s of the unit being switched off or stopping with an error; whether a stop by the thermostat clears it too is not known. Byte 5 is `80` in two messages in a row, starting 30 to 40 s after a stop. The bridge does not use this message yet. |
| `8d` | To `00` and, every half second, to `f0`: the indoor unit's state back. Byte 4 = byte 8 of `20` (power and mode), byte 5 = fan (low three bits of `20` byte 7), bytes 7-8 = room temperature and bytes 9-10 = pipe out temperature, 16 bits in 0.1 °C: equal to `2f` in 521 messages, and zero while the unit is off and for up to two minutes after it is switched on. `samsung_ac` reads this message as power figures, which it does not hold here. |
| `f4` | Byte 6 = DC link voltage in 2 V: 322 to 328 V while stopped, 304 to 324 V while running, the same range and the same ratio to the mains voltage as `f3` byte 9 of the multi split. Byte 4 minus 55 is probably the temperature of the inverter heat sink (the service manual lists a heat sink sensor): 2 K above the outdoor temperature in all 30 readings taken after ten minutes or more at rest, 3 to 8 K above it while heating at 1 to 4.3 A with the fan at 500 to 870 rpm, and climbing from 12 to 19 °C in seven minutes of cooling at 2.3 to 2.7 A with the fan at 260 rpm in air of 5 °C. Byte 7 is a current in whole amperes: at 50 Hz and above it is the input current of `f3` rounded, give or take one, while at 30 to 49 Hz it jumps between 0 and 5 from one message to the next. Possibly the compressor current, for which the manual lists a sensor of its own. |
| `82` | Two pages in turn, byte 4 = 1 or 2. Page 1 bytes 5 and 6 = the frequency ordered from the compressor (`f0` byte 5); the two differed in two messages (36 and 60) just after the start sequence let the compressor speed up. Byte 9 was 0 until the unit stopped with E554 and `2a` from then on, also after the error was cleared: the low byte of 554 (see [Errors](#errors)). Page 2 zero. |
| `a9` | Byte 8, low bits = steps of a start in heating: `01` from 20 s before the compressor starts, `02` 5 min 40 s after the start, `04` three minutes after that; the compressor stayed at 45 Hz or below until `04` and sped up within 20 s of it. Bit `0x80` was set a minute after `04` and stayed until the stop; a log that began mid-run showed `82`. `00` while stopped. Seen at one start. Byte 7 is `8f` in heating and at rest and `28` while cooling. |
| `80` | Byte 5 = stage, as `f3` byte 6 without the cooling bit. Byte 7 counts the steps of a start: `00` when the unit asks, `10`, `20`, `30` at 12 s intervals around the start of the compressor, `50` from two minutes later, and it keeps `50` after a stop. Byte 8 follows a stop: `02` for 62 s (the outdoor fan runs on), `03` until 3 min 7 s after the stop (probably the restart lock of the compressor), then `05`; both stops gave the same times to the second. Byte 9 bit `0x20` = cooling. |
| `c2` | Byte 11 is `10`, then `20`, for 12 s each around the start of the compressor (the same steps as `80` byte 7), else `00`. Byte 8 bit `0x80` = an error is active. Byte 4 `60` (`33` on the multi split), byte 9 `00` (`ff` there). |
| `f5` | The parameter readout of the multi split (byte 4 address, bytes 5 and 11 content) with more in it: bytes 6 to 9 constant `64 50 55 36`, byte 10 = highest input current since the compressor started, in 0.1 A (it followed `f3` byte 8 upwards, kept 20 while the current fell to 10, was never below the current and went to 0 at the stop), like `19` byte 9 of the multi split. |
| `88` | The error that is active: bytes 5-6 the code, byte 7 the address of the unit that raised it (see [Errors](#errors)). All zero otherwise. |
| `8f` | All zero in heating. While cooling, three 16-bit numbers in bytes 5-6, 7-8 and 9-10 that did not change in seven minutes: 250, 103 and 244. If they are temperatures in 0.1 °C, the middle one (10.3) is close to the 10.7 °C at which the indoor coil stayed through that run while the compressor sped up. Unknown. |
| `db` | Only when the unit is switched off: the indoor unit sends pages 1, 1, 2 and 3 within a second (byte 4 = page, byte 6 `04`), the outdoor unit answers once with page 1, all zero. Page 3 bytes 7-8 were `2a 5c` after 92.9 minutes switched on and `8b 2c` after a session that began 34.9 minutes before. Read low byte first (23594 and 11403), 256 per minute would make the first 92.2 minutes but the second 44.5, so it is not simply the time since the last switch-on. Unknown. |
| `e6` | Two constant pages, `01 01 93 1a 17 11 06` and `02 03 72 3c 17 11 17`: two software codes with their dates (see [Identification](#identification)). |
| `c9` | Pages 0 and 1 in the layout of the indoor unit's `28`: its product option code and its second option code, in turn. |

The indoor unit's `25` behaves differently here: byte 8 is `03` for 25 s, starting about 15 s
after each stop of the compressor, and byte 4 turns `01` a little under six minutes after the unit
is switched off, until it is switched on again. Unknown.

Checked the other way round against a two-hour log of the multi split (127 255 messages, four
indoor units, mostly stopped, with 14 minutes of heating at up to 2.8 kW at the end):

- `80`, `82`, `88`, `8d`, `8f`, `a9`, `c9`, `e6`, `f4` and `db` do not occur once.
- `c5` is all zero in all 5594 messages, through the heating run too, in which the unit used
  0.3 kWh. The remote's Usage option shows hours on that system, not kWh.
- `c2` never changes: `33 00 00 00 00 ff 00 00`, also at the start of the compressor.
- `f5` bytes 6 to 10 are zero: 256 addresses in turn with content in bytes 5 and 11 only.
- `25` byte 8 is `03` in 1955 of 1960 messages and `00` in the other five, so it does not mark the
  25 s after a stop there.

So the start steps, the stop steps and the session number of `db` are known from the single split
only.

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
- **`c5` of the single split** (energy in 0.1 kWh): when the meter had counted 1.0 kWh since
  the unit was switched on, 0.04 kWh of it for both systems at rest, the byte had turned 9 two
  minutes before; at 1.2 kWh it had stood at 10 for eight minutes. So the unit's own count agrees
  with the meter within the meter's 0.1 kWh steps. It seems to run a few percent low, which would
  be the 0.02 kWh it leaves out at a start.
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

Every message that either system sent in a day of logs is in the tables above (about 233 000
messages). No defrost happened in them, so what a defrost looks like, on either system, is still to
be seen; `f0` byte 4 was zero throughout.

Guesses, and what would settle each:

| What | Guess | What would settle it |
|---|---|---|
| `c5` byte 6, single split | Energy in 0.1 kWh, as shown by Usage | Readings of Usage at a noted time, against the byte at that second. Open: does a stop by the thermostat clear it, and what does it do through a defrost. |
| `f3` byte 7 | The discharge temperature the unit aims at (multi split: minus 55) | Long runs: the discharge temperature should settle near it, and the valve should close while it is below and open while it is above. On the single split the discharge temperature stayed 24 to 33 K below it for 80 minutes while the valve closed from 175 to 77 steps, but that unit is suspected of a fault, so this proves nothing yet. |
| `f4` byte 4 | Heat sink temperature + 55 | A defrost or a hot day: it should rise when the fan stops under load. |
| `f4` byte 7 | Compressor current in A | A clamp meter on a compressor lead. |
| `40` byte 11 | Bits: `0x04` heating, two bits of distance to the target | More thermostat cycles, and cooling near the target. |
| `8f` | Three targets of the cooling control, in 0.1 °C | A longer cooling run with another set temperature. |
| `a9` byte 7 | A constant per mode (`8f` heating, `28` cooling) | Other modes: dry, fan, auto. |
| `82` page 1 byte 9 | Low byte of the last error since power-up | A power cycle: does it return to 0? |
| `db` page 3 bytes 7-8 | A session figure of the indoor unit | More switch-offs after sessions of known length. |
| `24` byte 9 | Relative humidity | A hygrometer next to the unit for a day. |
| `1c` page 2 bytes 5 to 7 | Serial number | The label of an indoor unit. |
| `1c` pages 1 and 4, `21` page `40` | Software code and date | The production date on the label of an indoor unit (the second date reads 2020-08-25). |
| `28` codes 2 and 3 | Installation option codes | Entering an option code with the remote. |
| `ef` from the outdoor unit, byte 6 | One bit per indoor unit | A system with two or three indoor units. |
| `19` page `41` byte 10 (`fe`) | The mask of `d1` | A log taken with no controller registered. |
| `f3` byte 10, low nibble | A set point per port | Not known what to look for. |
| `25` bytes 4 and 8 | Markers of the indoor unit after a stop | Not known what to look for. |

Not understood, and constant in every log: the content of the `f5` tables; `c2` bytes 4 and 9;
`c1` byte 6 and `c3` byte 9 of the single split; `40` bytes 4 and 8; `23` byte 11; `21` page `48`;
`28` page 2 bytes 9 to 11 and page 3; `ef` in both directions; `1b`; `c6` bytes 4 to 6; `f1` byte
11 and `f5` bytes 6 to 9 of the single split; the bytes around the codes and dates in `f8`.
