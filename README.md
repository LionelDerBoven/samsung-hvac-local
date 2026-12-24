# Samsung HVAC Local

**Local control of Samsung air conditioners over the F1/F2 bus: an ESPHome bridge plus a Homey app.**

No cloud and no Samsung account in the loop. A small ESP32 board on the indoor unit's
F1/F2 bus speaks Samsung's NASA protocol. Home Assistant and Homey control it through the
encrypted ESPHome API. The Samsung app (SmartThings) keeps working next to it.

> Unofficial community project, not affiliated with or endorsed by Samsung.

## What you get

| Part | What it does |
|------|--------------|
| `esphome/`: bridge packages | Climate control: power, all modes, target temperature, fan incl. Turbo, swing, WindFree/Quiet/Fast/LongReach/Eco/Sleep. Room, outdoor and evaporator temperatures, humidity, outdoor power and cumulative energy, filter usage and reset, error code. Optional offline web UI (English, Dutch, French; light/dark theme) with a live log. |
| `homey-app/`: Homey app *(beta)* | One Homey device per indoor unit with all of the above, energy in Homey Energy, flow cards. |
| [`home-assistant/`](home-assistant/README.md): dashboard card | Live drawing of the refrigerant circuit of a single or multi-split, with all measurements in place. |
| [`CONTRACT.md`](CONTRACT.md) | The fixed bridge ↔ client agreement (entity names, grouping, versions). |

## Usage

1. **Hardware**: an ESP32 with an RS485 transceiver, e.g. M5Stack ATOM Lite + ATOMIC RS485 Base.
   - Connect **F1 → A** and **F2 → B** on the indoor unit's terminal block. Keep that order: some
     users report a bus error (C1.01) on the indoor unit with F1/F2 reversed.
   - Power, one of:
     - **USB-C** on the ATOM (5 V), from any USB power supply. The simplest option; no soldering.
     - **6/12–24 V DC** on the RS485 base, e.g. tapped from the indoor unit, so no separate adapter is needed.
       The 12 V pins differ between models: measure them with a multimeter before connecting.
   - Use one power source at a time, not both.
   - ⚠️ The terminal block also carries mains voltage (L/N). Switch off the breaker before working on it.
2. **Firmware**: copy [`esphome/example.yaml`](esphome/example.yaml) and
   [`esphome/secrets.yaml.example`](esphome/secrets.yaml.example). Set the unit addresses and names,
   then flash it with ESPHome (USB the first time, over the air after that).
3. **Find the addresses**: indoor units are usually `20.00.00`, `20.00.01`, … and the outdoor unit
   is `10.00.00`. With `log_level: "DEBUG"` the bridge logs list every address it discovers ("Discovered devices").
   Short addresses (indoor `00`, `01`, …, outdoor `c8`) mean an older, non-NASA system: use the
   `-non-nasa` unit packages, also on a system from 2019 (seen on a multi-split with an AJ080RCJ4EG).
4. **Connect**: add the bridge in Home Assistant (ESPHome integration) or in Homey (Samsung HVAC Local app).

| Your setup | Packages |
|------------|----------|
| Single split | bridge + board + 1× `units/indoor.yaml` + `units/outdoor.yaml` |
| Multi-split | bridge + board + 1× `units/indoor.yaml` **per indoor unit** + `units/outdoor.yaml` |
| Older, non-NASA system (logs list `00`, `01`, … and `c8`) | the same, with `units/indoor-non-nasa.yaml` and `units/outdoor-non-nasa.yaml` |
| Model without a feature (e.g. no WindFree) | set `cap_windfree: "false"` (see the `cap_*` substitutions) |
| Half-degree target temperature | set `target_step: "0.5"` (the AC accepts it; the Samsung app and remote show whole degrees) |

## Limits

- **Older, non-NASA units** (see above) report less: no presets, climate action, filter reset, display light
  or auto clean. Power is the unit's own figure where it sends one, else an estimate from the current
  (energy is counted by the bridge, and follows the unit's own counter where it has one; set `power_factor` if you can compare it with a real meter). This support is new and has had little testing on
  real units.
- **Deep standby**: some time after the AC is switched off, it stops talking on the bus. The
  bridge then shows no fresh data (`Bus active` off, status LED orange) until the AC wakes up.
- **Energy** is measured by the outdoor unit, so it does not include the indoor unit's fan.
  On a multi-split it is the total for all indoor units.
- **No beep control**: it is not exposed on the F1/F2 bus.
- **Display light**: the `Display light` switch (disabled by default in Home Assistant) works on NASA indoor
  units that answer message 0x4016. The unit does not report changes from the remote or the Samsung app, so
  the bridge reads the state at boot, after each command and when the unit is switched on or off.

## Home Assistant

The bridge is added by the built-in ESPHome integration; every indoor and outdoor unit becomes its own
device. Things worth knowing:

- **Climate action**: the thermostat card shows *Cooling*, *Heating*, *Idle*, … and the history graph is
  shaded while the unit works (`cap_hvac_action`). Set `cap_defrosting_action: "true"` to see *Defrosting*
  there too (Home Assistant 2026.11.1 or newer); the `Defrosting` binary sensor works on any version.
- **Energy dashboard**: add the outdoor unit's `Energy` sensor under *Settings → Dashboards → Energy →
  Individual devices*. It is the AC's own counter, so restarts of the bridge do not cause gaps or spikes.
- **Energy per room (multi-split)**: include [`extras/energy-split.yaml`](esphome/extras/energy-split.yaml)
  once per indoor unit for `Estimated power` / `Estimated energy` on each indoor unit. The outdoor power is
  split by the capacity each unit requests from the outdoor unit (NASA 0x4211), falling back to how
  far each room still is from its set temperature. The shares add up to the measured total, but per room it is an
  estimate. In the energy dashboard, add the outdoor `Energy` as the total and these as its children.
- **Outdoor diagnostics**: compressor frequency, discharge and condenser temperatures, fan speed, current,
  voltage, operation mode and a defrost cycle counter. They are disabled by default; enable them on the
  outdoor unit's device page. Not every model reports every value.
- **Alerts**: `Error` (outdoor unit) and `Filter alarm` (indoor unit) are *problem* binary sensors, ready
  for a notification automation. `Bus active` going off is normal in deep standby, so do not alert on it.
- **Display light**: enable the entity in Home Assistant first; use `switch.turn_on` / `switch.turn_off`
  rather than toggle, and check `Display light valid` if an automation depends on the state.

## Development

```bash
# validate / build with the pinned ESPHome container
podman run --rm -v "$PWD":/config ghcr.io/esphome/esphome:2026.12.2 config esphome/example.yaml
```

- `esphome/samsung-hvac-bridge.yaml`: core (bus component, contract, diagnostics)
- `esphome/units/`: indoor and outdoor unit packages; `esphome/boards/`: hardware packages
- `components/hvac_local/`: helper ESPHome component, loaded by the bridge package (web UI script, energy split)
- `components/hvac_local/energy_split.h`: power split per indoor unit; `non_nasa.h`: extra values of non-NASA systems ([protocol notes](docs/non-nasa-protocol.md)); unit tests in `esphome/test/` (`esphome/test/run.sh`)
- `esphome/test/multi-split.yaml`: CI build with every package and extra (`esphome compile esphome/test/multi-split.yaml`)
- `esphome/test/check_contract.py`: checks that entity names match between the packages, `CONTRACT.md` and the Homey app

Built on [esphome_samsung_hvac_bus](https://github.com/omerfaruk-aran/esphome_samsung_hvac_bus).

## Credits

Built by LDB Technology, with [Claude](https://claude.com/claude-code) (Anthropic) as co-author.

## License

[GPL-3.0-or-later](LICENSE)
