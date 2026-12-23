# Home Assistant card: live refrigerant circuit

Draws a non-NASA multi-split (`units/outdoor-non-nasa.yaml` with one to four
`units/indoor-non-nasa.yaml`) as a schematic: compressor, four-way valve, outdoor coil, expansion
valves, pipes and rooms, each with its measurement. Flow direction and colours follow the
four-way valve (heating, cooling, defrosting). Click a value for its history, or a room for its
thermostat. On narrow screens the card switches to a tall layout.

## Install

1. Copy `samsung-multisplit-card.js` to `/config/www/`. If you had to create the `www` directory,
   restart Home Assistant.
2. *Settings → Dashboards → ⋮ → Resources → Add resource*: URL `/local/samsung-multisplit-card.js?v=1`,
   type *JavaScript module*. If the menu does not
   show *Resources*, open `/config/lovelace/resources` directly. Raise the number
   after `v=` when you update the file, so that browsers load the new one.
3. Add a *Manual* card, best in a view of type *Panel (single card)*:

```yaml
type: custom:samsung-multisplit-card
title: Air conditioning
outdoor: Outdoor unit
rooms: # device names in the order of the ports, A first
  - Living
  - Bedroom
```

The card finds the entities by device, so renamed entity ids do not matter.

| Option | |
|--------|---|
| `outdoor` | Device name of the outdoor unit (required) |
| `rooms` | Device names of 1 to 4 indoor units, port A first (required). An entry can also be `{device: …, name: …}` to show another name |
| `title`, `model` | Texts in the header and under "Outdoor unit" |
| `layout` | `auto` (default), `wide` or `tall` |
| `language` | `en` or `pl`; default: the language of Home Assistant |
| `hints` | `false` hides the list of missing entities below the drawing |
| `entities` | Overrides, e.g. `power: sensor.my_meter`. Keys: see `OUTDOOR` in the source; in a room entry, see `INDOOR` |

## What is measured and what is not

- The numbers are the bridge's entities. Pipe colours are not measurements: they show the state the
  refrigerant should have in that part of the circuit.
- *Defrosting* is concluded, not reported: the compressor runs with the four-way valve off while a
  room is set to heat.
- Without `Compressor frequency` the card takes the compressor as running above 60 W. That power is
  a one-minute average, so the drawing then lags by up to a minute.
- Which pipe temperature belongs to gas and which to liquid is inferred, see
  [the protocol notes](../docs/non-nasa-protocol.md).
