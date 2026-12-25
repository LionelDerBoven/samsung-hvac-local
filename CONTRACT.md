# Bridge contract (v1)

The contract is the fixed agreement between a **bridge** (an ESPHome node built from the
`esphome/` packages) and a **client** (the Samsung HVAC Local Homey app, or anything else
that speaks the ESPHome native API). A client that follows this document works with every
bridge that follows it, whatever board, unit names or language the owner chose.

## 1. Recognising a bridge

| Where | Value |
|-------|-------|
| `DeviceInfo.project_name` | `ldbtechnology.samsung_hvac_local` |
| `DeviceInfo.project_version` | bridge version (SemVer) |
| text sensor `Contract` (main device) | contract version, `"1"` |

Discovery: mDNS service `_esphomelib._tcp`; the TXT record `project_name` carries the same
value, so a client can filter before connecting.

A client must refuse (or offer manual mapping for) a contract major version it does not know.

## 2. Grouping: units are sub-devices

Every Samsung unit is an ESPHome **sub-device** (`DeviceInfo.devices`). Each entity carries the
`device_id` of the unit it belongs to. Bridge-level entities use `device_id` 0 (the main device).

| Unit kind | How to recognise it |
|-----------|---------------------|
| Indoor unit | the sub-device has a `climate` entity named `Climate` |
| Outdoor unit | the sub-device has a `sensor` named `Outdoor temperature` |

Sub-device names are chosen by the owner (e.g. "Living", "Outdoor unit") and are only used as
display names. A bridge has one outdoor unit and one or more indoor units (multi-split).

## 3. Entities

Clients match on **domain + entity name** inside a sub-device (equivalently domain +
`object_id`). Names are English and fixed; owners rename entities in their home-automation
system, not in the bridge. Every entity is optional: a client hides what is missing.

### Indoor unit

| Domain | Name (`object_id`) | Unit | Meaning |
|--------|--------------------|------|---------|
| climate | `Climate` (`climate`) | °C | Power, mode, target and current temperature, fan mode, swing, preset. Supported values are in the entity traits. |
| sensor | `Room temperature` (`room_temperature`) | °C | Room temperature at the indoor unit |
| sensor | `Room humidity` (`room_humidity`) | % | Relative humidity |
| sensor | `EVA in temperature` (`eva_in_temperature`) | °C | Evaporator inlet (diagnostic) |
| sensor | `EVA out temperature` (`eva_out_temperature`) | °C | Evaporator outlet (diagnostic) |
| sensor | `Filter usage` (`filter_usage`) | % | Filter usage, 100 % = clean the filter (non-NASA: the unit's own counter, message 1C) |
| sensor | `Filter hours` (`filter_hours`) | h | Hours since the last filter reset (NASA 0x4222) |
| sensor | `Filter capacity` (`filter_capacity`) | h | Hours until a cleaning is due (NASA 0x42E5) |
| binary_sensor | `Filter alarm` (`filter_alarm`) | | On = the unit asks for a filter cleaning (NASA 0x4027, non-NASA message 20) |
| button | `Filter reset` (`filter_reset`) | | Resets the filter counter (NASA 0x4025) |
| switch | `Auto clean` (`auto_clean`) | | Automatic cleaning after cooling |
| binary_sensor | `Defrosting` (`defrosting`) | | On while the unit defrosts (NASA 0x402E) |
| switch | `Display light` (`display_light`) | | Display of the indoor unit on/off (NASA 0x4016). The unit does not report changes made elsewhere; the bridge reads it at boot, after each command and on power changes. |
| binary_sensor | `Display light valid` (`display_light_valid`) | | On when `Display light` holds a confirmed state (diagnostic) |
| sensor | `Capacity request` (`capacity_request`) | kW | Capacity the unit requests from the outdoor unit (NASA 0x4211, non-NASA message 40 with an inferred scale; diagnostic) |
| sensor | `Fan speed` (`fan_speed`) | rpm | Indoor fan (non-NASA only, diagnostic) |
| binary_sensor | `Demand` (`demand`) | | On while the unit asks the outdoor unit for heating or cooling (non-NASA only, diagnostic) |
| binary_sensor | `WindFree` (`windfree`) | | On while WindFree is active, as set with the remote. Read only (non-NASA only) |
| binary_sensor | `Quiet` (`quiet`) | | On while Quiet (or Comfort) is active, as set with the remote. Read only (non-NASA only) |
| text_sensor | `Error history` (`error_history`) | | Error codes the unit remembers, e.g. `E161, E161, E559`; `none` when empty (non-NASA only, inferred, diagnostic) |
| sensor | `Estimated power` (`estimated_power`) | W | Optional (`extras/energy-split.yaml`): this unit's share of the outdoor power. An estimate. |
| sensor | `Estimated energy` (`estimated_energy`) | kWh | Optional: cumulative `Estimated power`, kept across bridge restarts |

**Climate values**:
- Modes: `OFF`, `COOL`, `HEAT`, `DRY`, `FAN_ONLY`, `AUTO`.
- Fan modes: `AUTO`, `LOW`, `MEDIUM`, `HIGH`, plus the custom fan mode `Turbo`. Bridges before 0.2.0, or with
  `fan_mode_medium: "false"`, report the middle speed as `MIDDLE`; clients accept both.
- Swing: `OFF`, `VERTICAL`, `HORIZONTAL`, `BOTH`.
- Presets: `NONE`, `ECO`, `SLEEP`, plus the custom presets `Quiet`, `Fast`, `LongReach`, `WindFree`.

- Action (from bridge 0.2.0, NASA thermo state 0x4028): `OFF`, `COOLING`, `HEATING`, `DRYING`, `FAN`, `IDLE`, and
  `DEFROSTING` only with `cap_defrosting_action: "true"`. Clients that do not use it can ignore it.

Each bridge only advertises what the owner enabled, through the `cap_*` substitutions.

Behaviour of the unit itself, so clients can explain it:
- WindFree only works in COOL or DRY.
- Quiet and Fast depend on the mode.
- Good Sleep in the Samsung app is the `SLEEP` preset. With WindFree on, Good Sleep is not a preset on the bus: the
  unit keeps `WindFree` and only lowers its own working target (NASA 0x4202, e.g. 24.0 → 23.0 °C) while the set
  temperature stays the same. The Samsung Wi-Fi module sends that command over the display cable, not over F1/F2, so
  a bridge cannot switch WindFree and Sleep on together; the bus has one preset value at a time.

### Outdoor unit

| Domain | Name (`object_id`) | Unit | Meaning |
|--------|--------------------|------|---------|
| sensor | `Outdoor temperature` (`outdoor_temperature`) | °C | Outside air temperature |
| sensor | `Power` (`power`) | W | Instantaneous power of the outdoor unit |
| sensor | `Energy` (`energy`) | kWh | **Cumulative** energy of the outdoor unit, counted by the AC itself (survives bridge restarts). Matches the Samsung app's value. |
| sensor | `Error code` (`error_code`) | | 0 = no error, otherwise the Samsung error code |
| binary_sensor | `Error` (`error`) | | On while `Error code` is not 0 |
| sensor | `Current` (`current`) | A | Diagnostic |
| sensor | `Voltage` (`voltage`) | V | Diagnostic |
| sensor | `Mains voltage` (`mains_voltage`) | V | Estimated from the DC link voltage of the inverter (non-NASA only, inferred, diagnostic) |
| text_sensor | `Operation mode` (`operation_mode`) | | Outdoor driving mode, e.g. `OP_NORMAL`, `OP_DEICE` (NASA 0x8001, diagnostic) |
| sensor | `Compressor frequency` (`compressor_frequency`) | Hz | Running frequency (NASA 0x8238, diagnostic) |
| sensor | `Compressor target frequency` (`compressor_target_frequency`) | Hz | NASA 0x8237, diagnostic |
| sensor | `Discharge temperature` (`discharge_temperature`) | °C | Compressor discharge (NASA 0x820A, non-NASA message C0, diagnostic) |
| sensor | `Condenser out temperature` (`condenser_out_temperature`) | °C | Outdoor heat exchanger outlet (NASA 0x8218, diagnostic) |
| sensor | `Fan speed` (`fan_speed`) | rpm | Outdoor fan (NASA 0x823D, non-NASA message F0, diagnostic) |
| sensor | `Defrost cycles` (`defrost_cycles`) | | Defrost cycles seen by the bridge, cumulative (diagnostic) |
| sensor | `Total capacity request` (`total_capacity_request`) | kW | Capacity requested by all indoor units together (non-NASA only, diagnostic) |
| sensor | `Condenser temperature` (`condenser_temperature`) | °C | Middle of the outdoor heat exchanger (non-NASA only, diagnostic) |
| sensor | `Compressor sump temperature` (`compressor_sump_temperature`) | °C | Non-NASA only, diagnostic |
| sensor | `Expansion valve A` (`expansion_valve_a`), `Expansion valve B` (`expansion_valve_b`), `Expansion valve C` (`expansion_valve_c`), `Expansion valve D` (`expansion_valve_d`) | steps | Valve positions (non-NASA only, diagnostic) |
| sensor | `Port A gas pipe temperature` (`port_a_gas_pipe_temperature`), `Port A liquid pipe temperature` (`port_a_liquid_pipe_temperature`), `Port B gas pipe temperature` (`port_b_gas_pipe_temperature`), `Port B liquid pipe temperature` (`port_b_liquid_pipe_temperature`), `Port C gas pipe temperature` (`port_c_gas_pipe_temperature`), `Port C liquid pipe temperature` (`port_c_liquid_pipe_temperature`), `Port D gas pipe temperature` (`port_d_gas_pipe_temperature`), `Port D liquid pipe temperature` (`port_d_liquid_pipe_temperature`) | °C | Pipe temperatures at each port of the outdoor unit (non-NASA only, inferred, diagnostic) |
| binary_sensor | `Four-way valve` (`four_way_valve`) | | On while the valve is energised for heating (non-NASA only, diagnostic) |

Power and energy cover the outdoor unit. On a multi-split they are the total for all indoor
units, so clients should show them on the outdoor unit, not divide them over indoor units.

### Bridge (main device, `device_id` 0)

| Domain | Name | Meaning |
|--------|------|---------|
| text_sensor | `Contract` | Contract version (`"1"`) |
| binary_sensor | `Bus active` | AC data seen in the last 5 minutes. **Off is normal in deep standby**: the AC stops talking on the bus some time after it is switched off. |
| sensor | `WiFi signal`, `Uptime` | Diagnostics |
| text_sensor | `IP address`, `MAC address` | Diagnostics |
| button | `Restart` | Restarts the bridge (the AC keeps running) |

## 4. Versioning

- Adding an entity or a value: **minor** change, the contract stays `1`.
- Renaming or removing an entity, or changing a unit or the meaning of a value: **major** change.
  The contract becomes `2`, and clients must handle both during a transition.
