/*
 * Samsung HVAC Local: live refrigerant circuit of an air conditioner, as a Home Assistant card.
 * One outdoor unit with one (single split) to four (multi-split) indoor units.
 *
 * type: custom:samsung-hvac-card
 * outdoor: Outdoor unit          # device name of the outdoor unit
 * rooms: [Living, Bedroom]       # device names of the indoor units, ports A to D in order
 *
 * Only what the system reports is drawn. See README.md in this directory for all options.
 * No dependencies, no build step.
 */

const TEXT = {
  en: {
    outdoor: "OUTDOOR UNIT", heating: "Heating", cooling: "Cooling", defrost: "Defrosting", standby: "Compressor off",
    noData: "No data from the bridge", error: "Error", ok: "No errors",
    hotGas: "hot gas", liquid: "liquid", cold: "cold mixture", suction: "suction gas",
    air: "OUTSIDE AIR", coil: "COIL", discharge: "DISCHARGE", sump: "SUMP", valve4: "4-way valve", compressor: "compressor",
    target: "target", gas: "GAS", liq: "LIQUID", set: "set", pipeIn: "Pipe in", pipeOut: "Pipe out", request: "Request", power: "Power ≈",
    kPower: "POWER", kEnergy: "ENERGY", kCurrent: "CURRENT", kVoltage: "VOLTAGE", kRequest: "REQUEST", kDefrosts: "DEFROSTS",
    off: "Off", heats: "Heating", cools: "Cooling", idle: "Idle", waits: "Waiting", fan: "Fan", dries: "Drying",
    quiet: "Quiet", filter: "Clean the filter", missing: "Not found", kVoltageDc: "DC VOLTAGE", fast: "Fast",
    hint: "No value, because these entities of the outdoor unit are disabled: ",
  },
  pl: {
    outdoor: "JEDNOSTKA ZEWNĘTRZNA", heating: "Grzanie", cooling: "Chłodzenie", defrost: "Odszranianie", standby: "Sprężarka stoi",
    noData: "Brak danych z mostka", error: "Błąd", ok: "Bez błędów",
    hotGas: "gorący gaz", liquid: "ciecz", cold: "zimna mieszanina", suction: "gaz ssany",
    air: "POWIETRZE", coil: "WYMIENNIK", discharge: "TŁOCZENIE", sump: "MISKA SPR.", valve4: "zawór 4D", compressor: "sprężarka",
    target: "zadane", gas: "GAZ", liq: "CIECZ", set: "zadana", pipeIn: "Rura wej.", pipeOut: "Rura wyj.", request: "Żądanie", power: "Pobór ≈",
    kPower: "MOC", kEnergy: "ENERGIA", kCurrent: "PRĄD", kVoltage: "NAPIĘCIE", kRequest: "ŻĄDANIE", kDefrosts: "ODSZRANIANIA",
    off: "Wyłączona", heats: "Grzeje", cools: "Chłodzi", idle: "Czuwa", waits: "Czeka", fan: "Wentyluje", dries: "Osusza",
    quiet: "Cichy", filter: "Wyczyść filtr", missing: "Nie znaleziono", kVoltageDc: "NAPIĘCIE DC", fast: "Turbo",
    hint: "Brak wartości, bo te encje jednostki zewnętrznej są wyłączone: ",
  },
};

// Entity names as the bridge packages define them; a list where NASA and non-NASA units differ
const OUTDOOR = {
  power: "Power", energy: "Energy", air: "Outdoor temperature", errorCode: "Error code", error: "Error",
  frequency: "Compressor frequency", targetFrequency: "Compressor target frequency", current: "Current", voltage: "Voltage",
  request: "Total capacity request", fan: "Fan speed", discharge: "Discharge temperature", coil: ["Condenser temperature", "Condenser out temperature"],
  sump: "Compressor sump temperature", valve4: "Four-way valve", defrosts: "Defrost cycles",
};
const INDOOR = {
  climate: "Climate", temperature: "Room temperature", pipeIn: "EVA in temperature", pipeOut: "EVA out temperature",
  fan: "Fan speed", request: "Capacity request", demand: "Demand", filter: "Filter alarm", windFree: "WindFree", quiet: "Quiet",
  power: "Estimated power", defrosting: "Defrosting",
};
const PORTS = ["A", "B", "C", "D"];
const ROOM_H = 166;
const GAS_Y = 50; // pipe heights within a room row
const LIQUID_Y = 125;

const slug = (s) =>
  String(s).replace(/[łŁ]/g, "l").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase().replace(/[^a-z0-9]+/g, "_").replace(/^_|_$/g, "");
const usable = (s) => s && s.state !== "unavailable" && s.state !== "unknown";
const num = (s) => (usable(s) && Number.isFinite(Number(s.state)) ? Number(s.state) : NaN);

const pipe = (id, d) =>
  `<g class="pipe" data-pipe="${id}"><path class="casing" d="${d}"/><path class="tube" d="${d}"/><path class="flow" d="${d}"/></g>`;
const tag = (key, label, x, y, w = 112) =>
  `<g class="tag" data-more="${key}"><rect x="${x}" y="${y}" width="${w}" height="46" rx="5"/>` +
  `<text class="label" x="${x + 8}" y="${y + 17}">${label}</text><text class="value" data-v="${key}" x="${x + w - 8}" y="${y + 38}">–</text></g>`;
const fan = (key, x, y, r) => {
  const blade = `M0,0 C${r * 0.5},${-r * 0.15} ${r * 0.55},${-r * 0.7} ${r * 0.1},${-r * 0.82} C${-r * 0.25},${-r * 0.7} ${-r * 0.1},${-r * 0.3} 0,0`;
  return `<g transform="translate(${x} ${y})"><circle class="ring" r="${r}"/><g class="fan" data-fan="${key}">` +
    [0, 120, 240].map((a) => `<path d="${blade}" transform="rotate(${a})"/>`).join("") + `<circle class="hub" r="${r * 0.14}"/></g></g>`;
};

// has(key): the system has this entity, enabled or not. What it does not have is left out.
function drawing(tall, rooms, t, has) {
  const g = tall
    ? { w: 640, liquidX: 60, gasX: 30, eevX: 94, tagX: 124, roomX: 245, row0: 840, step: 178, outW: 620, outH: 700 }
    : { w: 1315, liquidX: 535, gasX: 610, eevX: 690, tagX: 778, roomX: 920, row0: 70, step: 182, outW: 740, outH: 712 };
  // Fewer rooms than ports: centred beside the outdoor unit
  if (!tall) g.row0 += (712 - rooms * g.step + (g.step - ROOM_H)) / 2;
  const rowsEnd = g.row0 + rooms * g.step - (g.step - ROOM_H);
  const bottom = tall ? rowsEnd : 782;
  const height = tall ? bottom + 10 : bottom + 90;
  const y = (i, dy) => g.row0 + i * g.step + dy;
  const last = rooms - 1;
  let s = "";

  s += `<rect class="panel" x="10" y="70" width="${g.outW}" height="${g.outH}" rx="10"/>`;
  s += `<text class="title" x="28" y="98">${t.outdoor}</text><text class="sub" data-v="model" x="28" y="118"></text>`;
  [["hot", t.hotGas], ["warm", t.liquid], ["cold", t.cold], ["suction", t.suction]].forEach(([c, label], i) => {
    const x = tall ? 330 + (i % 2) * 148 : 290 + [0, 108, 180, 325][i];
    const ly = tall ? 92 + Math.floor(i / 2) * 20 : 93;
    s += `<line class="key ${c}" x1="${x}" y1="${ly - 5}" x2="${x + 18}" y2="${ly - 5}"/><text class="sub" x="${x + 24}" y="${ly}">${label}</text>`;
  });

  // Headers first, so that the branches to the rooms pass over them
  if (tall) {
    s += pipe("gasMain", `M330,474 V790 H${g.gasX} V${y(last, GAS_Y)}`);
    s += pipe("liquidMain", `M${g.liquidX},${y(last, LIQUID_Y)} V812 H470 V195 H430`);
  } else {
    s += pipe("liquidMain", `M${g.liquidX},${y(last, LIQUID_Y)} V195 H430`);
    s += pipe("gasMain", `M330,474 V765 H${g.gasX} V${y(0, GAS_Y)}`);
  }
  s += pipe("suction", "M354,450 H440 V620 H200");
  s += pipe("discharge", "M130,530 V450 H306");
  s += pipe("coil", "M330,300 V426");

  s += fan("outdoor", 115, 212, 62);
  if (has("fan")) s += `<text class="value mid" data-more="fan" data-v="fan" x="115" y="300">–</text>`;
  s += `<rect class="coil" data-coil="outdoor" x="220" y="130" width="210" height="170" rx="6"/>`;
  for (let x = 236; x < 420; x += 14) s += `<line class="fin" x1="${x}" y1="140" x2="${x}" y2="290"/>`;
  const tags = [["air", t.air, 25, 316], ["coil", t.coil, 345, 316], ["discharge", t.discharge, 150, 388], ["sump", t.sump, 74, 704]];
  s += tags.filter(([key]) => has(key)).map((a) => tag(...a)).join("");

  s += `<g data-more="valve4"><circle class="node" cx="330" cy="450" r="25"/>` +
    `<path class="way heatWay" d="M306,450 Q330,450 330,474 M330,426 Q330,450 354,450"/>` +
    `<path class="way coolWay" d="M306,450 Q330,450 330,426 M330,474 Q330,450 354,450"/>` +
    `<text class="sub" x="364" y="432">${t.valve4}</text></g>`;
  s += `<g data-more="frequency"><rect class="node compressor" x="60" y="530" width="140" height="160" rx="26"/>` +
    `${has("frequency") ? '<text class="big mid" data-v="frequency" x="130" y="606">–</text>' : ""}<text class="sub mid" x="130" y="632">${t.compressor}</text>` +
    `<text class="sub mid" data-v="targetFrequency" x="130" y="656"></text></g>`;

  for (let i = 0; i < rooms; i++) {
    const top = y(i, 0), gy = y(i, GAS_Y), ly = y(i, LIQUID_Y), rx = g.roomX, p = PORTS[i], r = `r${i}.`;
    s += pipe(`gas${i}`, `M${g.gasX},${gy} H${rx + 22}`);
    // The valve splits the liquid line: header side and room side carry a different state
    s += pipe(`liquidRoom${i}`, `M${rx + 22},${ly} H${g.eevX}`) + pipe(`liquidHead${i}`, `M${g.eevX},${ly} H${g.liquidX}`);
    s += `<g data-more="valve${p}"><path class="node eev" data-eev="${i}" d="M${g.eevX - 13},${ly - 11} L${g.eevX + 13},${ly + 11} V${ly - 11} L${g.eevX - 13},${ly + 11} Z"/>` +
      `<text class="sub mid" x="${g.eevX}" y="${ly - (has(`valve${p}`) ? 32 : 17)}">EEV</text>` +
      (has(`valve${p}`) ? `<text class="value small mid" data-v="valve${p}" x="${g.eevX}" y="${ly - 16}">–</text>` : "") + `</g>`;
    for (const [key, label, py] of [[`gas${p}`, t.gas, gy], [`liquid${p}`, t.liq, ly]])
      s += has(key) ? tag(key, `${label} ${p}`, g.tagX, py - 23) : `<text class="sub mid" x="${g.tagX + 56}" y="${py - 14}">${label}</text>`;

    s += `<g data-room="${i}"><rect class="panel room" data-more="${r}climate" x="${rx}" y="${top}" width="385" height="${ROOM_H}" rx="10"/>` +
      `<rect class="coil" data-coil="${i}" x="${rx + 22}" y="${top + 36}" width="46" height="104" rx="5"/>` +
      `<path class="fin" d="M${rx + 22},${gy} h34 v15 h-22 v15 h22 v15 h-22 v15 h22 v15 h-34" fill="none"/>` +
      `<text class="name" data-more="${r}climate" x="${rx + 84}" y="${top + 27}">${rooms > 1 ? `<tspan class="port">${p} </tspan>` : ""}<tspan data-v="${r}name"></tspan></text>` +
      `<text class="status" data-v="${r}status" x="${rx + 373}" y="${top + 27}"></text>` +
      `<text class="huge" data-more="${r}temperature" data-v="${r}temperature" x="${rx + 84}" y="${top + 82}">–</text>` +
      `<text class="sub" data-more="${r}climate" data-v="${r}set" x="${rx + 84}" y="${top + 106}"></text>` +
      `<g data-more="${r}fan">${fan(i, rx + 212, top + 72, 21)}${has(r + "fan") ? `<text class="sub mid" data-v="${r}fan" x="${rx + 212}" y="${top + 116}">–</text>` : ""}</g>`;
    ["pipeIn", "pipeOut", "request", "power"].filter((k) => has(r + k)).forEach((k, n) => {
      const ty = top + 58 + n * 23;
      s += `<g data-more="${r}${k}"><text class="sub" x="${rx + 250}" y="${ty}">${t[k]}</text><text class="value small" data-v="${r}${k}" x="${rx + 373}" y="${ty}">–</text></g>`;
    });
    s += `<text class="flags" data-v="${r}flags" x="${rx + 84}" y="${top + 151}"></text></g>`;
  }

  // Junctions of the branches with the two main lines; with one room just a rounded corner
  const dot = rooms > 1 ? 7 : 3.5;
  for (let i = 0; i < rooms; i++) {
    s += `<circle class="dot" data-dot="gasMain" cx="${g.gasX}" cy="${y(i, GAS_Y)}" r="${dot}"/>` +
      `<circle class="dot" data-dot="liquidMain" cx="${g.liquidX}" cy="${y(i, LIQUID_Y)}" r="${dot}"/>`;
  }

  const kpis = [["power", t.kPower], ["energy", t.kEnergy], ["request", t.kRequest], ["current", t.kCurrent], ["voltage", has("valve4") ? t.kVoltageDc : t.kVoltage], ["defrosts", t.kDefrosts]].filter(([key]) => has(key));
  const kw = 1305 / kpis.length;
  kpis.forEach(([key, label], i) => {
    const x = tall ? 490 : 10 + i * kw;
    const ky = tall ? 134 + i * 104 : bottom + 14;
    const w = tall ? 130 : kw - 10;
    s += `<g class="kpi" data-more="${key}"><rect x="${x}" y="${ky}" width="${w}" height="${tall ? 88 : 66}" rx="8"/>` +
      `<text class="label" x="${x + 12}" y="${ky + 24}">${label}</text><text class="kvalue" data-v="${key}" x="${x + 12}" y="${ky + (tall ? 62 : 52)}">–</text></g>`;
  });
  return `<svg viewBox="0 60 ${g.w} ${height - 60}" role="group">${s}</svg>`;
}

const CSS = `
:host { display: block; }
ha-card, .card { display: block; background: #10161c; color: #dfe7ee; border-radius: var(--ha-card-border-radius, 12px); overflow: hidden; padding: 12px;
  font-family: var(--ha-font-family-body, Roboto, system-ui, sans-serif); }
header { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; padding: 2px 4px 10px; }
header b { font-size: 17px; font-weight: 600; margin-right: auto; }
.chip { font-size: 13px; padding: 4px 11px; border-radius: 99px; border: 1px solid #3a4854; color: #b8c4ce; }
.chip.heat, .chip.defrost { border-color: #e2683c; color: #ffb08f; } .chip.cool { border-color: #3f8fe0; color: #a5cffb; }
.chip.bad { border-color: #ff5a52; background: #5a1a1a; color: #fff; }
footer { font-size: 13px; color: #95a3af; padding: 8px 4px 0; } footer:empty { display: none; }
svg { display: block; width: 100%; height: auto; font-variant-numeric: tabular-nums; }
text { fill: #dfe7ee; font-size: 15px; }
.panel { fill: #172028; stroke: #2c3944; } .title { font-size: 16px; font-weight: 600; }
.sub { fill: #a3b1bd; font-size: 14.5px; } .label { fill: #a3b1bd; font-size: 13px; }
.value { font-size: 19px; font-weight: 600; text-anchor: end; } .value.small { font-size: 15.5px; }
.mid, .value.mid { text-anchor: middle; } .big { font-size: 30px; font-weight: 600; } .huge { font-size: 30px; font-weight: 600; }
.kvalue { font-size: 23px; font-weight: 600; } .name { font-size: 17px; font-weight: 600; } .port { fill: #8fa0ae; }
.status { font-size: 15px; text-anchor: end; fill: #a3b1bd; } .status.heat { fill: #ff9b73; } .status.cool { fill: #7dbcff; }
.flags { font-size: 14.5px; fill: #f2c14e; }
.tag.none { display: none; }
.tag rect, .kpi rect { fill: #0c1116; stroke: #33424e; }
.ring { fill: #0f151a; stroke: #3b4a56; stroke-width: 2; } .fan path { fill: #7f93a3; } .hub { fill: #c5d0d9; }
.fan.spin { animation: spin var(--turn, 2s) linear infinite; }
.coil { fill: #0f151a; stroke: #3b4a56; stroke-width: 2; } .coil.hot { fill: #40201a; stroke: #b9553a; } .coil.cold { fill: #12304a; stroke: #3d7db8; }
.fin { stroke: #6d7f8d; stroke-width: 2; }
.node { fill: #10161c; stroke: #6d7f8d; stroke-width: 2; } .compressor.on { stroke: #f0a03c; stroke-width: 3; }
.eev { fill: #2a3741; } .eev.open { fill: #dfe7ee; }
.way { fill: none; stroke: none; stroke-width: 5; } .heating .heatWay, .cooling .coolWay { stroke: #dfe7ee; }
.pipe path { fill: none; stroke-linejoin: round; } .casing { stroke: #172028; stroke-width: 15; } .tube { stroke: #3a4752; stroke-width: 7; }
.flow { stroke: #fff; stroke-width: 2.5; stroke-dasharray: 7 15; opacity: 0; }
.hot .tube, .key.hot { stroke: #ee4b3f; } .warm .tube, .key.warm { stroke: #f0a03c; }
.cold .tube, .key.cold { stroke: #38c3d6; } .suction .tube, .key.suction { stroke: #3f7fe8; }
.key { stroke-width: 6; }
.dot { fill: #3a4752; } .dot.hot { fill: #ee4b3f; } .dot.warm { fill: #f0a03c; } .dot.cold { fill: #38c3d6; } .dot.suction { fill: #3f7fe8; }
.run .flow { opacity: .85; animation: flow 1s linear infinite; } .run.reverse .flow { animation-direction: reverse; }
.run.trickle .tube { opacity: .45; } .run.trickle .flow { opacity: .4; animation-duration: 3.5s; }
.off { opacity: .55; }
[data-more].link { cursor: pointer; } [data-more].link:focus-visible { outline: 2px solid #7dbcff; }
.dead svg { opacity: .45; }
@keyframes flow { to { stroke-dashoffset: -22; } } @keyframes spin { to { transform: rotate(360deg); } }
@media (prefers-reduced-motion: reduce) { .flow, .fan.spin { animation: none !important; } }
`;

class SamsungHvacCard extends HTMLElement {
  static getStubConfig(hass) {
    const names = (entity) =>
      Object.values(hass.entities || {}).filter((e) => e.name === entity && hass.devices[e.device_id])
        .map((e) => hass.devices[e.device_id].name_by_user || hass.devices[e.device_id].name);
    return { outdoor: names(OUTDOOR.air)[0] || "Outdoor unit", rooms: names(INDOOR.pipeIn).slice(0, 4) };
  }

  setConfig(config) {
    if (!config.outdoor) throw new Error("outdoor: the device name of the outdoor unit is required");
    if (!Array.isArray(config.rooms) || !config.rooms.length || config.rooms.length > 4)
      throw new Error("rooms: list the device names of 1 to 4 indoor units, port A first");
    this._config = { ...config, rooms: config.rooms.map((r) => (typeof r === "string" ? { device: r } : r)) };
    this._ids = this._tall = undefined;
    if (this._hass) this._refresh();
  }

  set hass(hass) {
    const old = this._hass;
    this._hass = hass;
    if (!this._config) return;
    if (!old || !this._ids || old.entities !== hass.entities || old.devices !== hass.devices || old.language !== hass.language) {
      this._ids = undefined;
      this._refresh();
    } else if (Object.values(this._ids).some((id) => id && old.states[id] !== hass.states[id])) this._update();
  }

  connectedCallback() {
    this._observer = new ResizeObserver(() => this._config && this._hass && this._refresh());
    this._observer.observe(this);
  }
  disconnectedCallback() { this._observer?.disconnect(); }
  getCardSize() { return 12; }
  getGridOptions() { return { columns: "full", min_columns: 6 }; }

  // Entity ids by key of the device with this name. Several devices can share a name (the same air
  // conditioner through SmartThings, for instance): the one with the most matching entities wins.
  _find(deviceName, names, all) {
    const { devices = {}, states } = this._hass;
    const wanted = slug(deviceName);
    const nameOf = (e, d) => {
      const friendly = states[e.entity_id]?.attributes.friendly_name || "";
      const own = [d.name_by_user, d.name].find((n) => n && friendly.startsWith(n + " "));
      return [e.name, e.original_name, own && friendly.slice(own.length + 1)].filter(Boolean).map(slug);
    };
    let best = {};
    for (const d of Object.values(devices)) {
      if (d.id !== deviceName && ![d.name_by_user, d.name].some((n) => n && slug(n) === wanted)) continue;
      const found = {};
      for (const e of all) {
        if (e.device_id !== d.id) continue;
        const have = nameOf(e, d);
        for (const [key, value] of Object.entries(names)) {
          const match = [value].flat().map(slug).some((n) => have.includes(n) || e.entity_id.endsWith(`.${wanted}_${n}`));
          if (match && (key === "climate") === e.entity_id.startsWith("climate.")) found[key] ??= e.entity_id;
        }
      }
      if (Object.keys(found).length > Object.keys(best).length) best = found;
    }
    return best;
  }

  _resolve() {
    const out = { ...OUTDOOR };
    this._config.rooms.forEach((_, i) => {
      const p = PORTS[i];
      out[`valve${p}`] = `Expansion valve ${p}`;
      out[`gas${p}`] = `Port ${p} gas pipe temperature`;
      out[`liquid${p}`] = `Port ${p} liquid pipe temperature`;
    });
    const enabled = Object.values(this._hass.entities || {});
    const collect = (all) => {
      const ids = { ...this._find(this._config.outdoor, out, all) };
      this._config.rooms.forEach((room, i) => {
        for (const [k, id] of Object.entries(this._find(room.device, INDOOR, all))) ids[`r${i}.${k}`] = id;
      });
      return ids;
    };
    this._ids = { ...collect(enabled), ...this._config.entities };
    this._config.rooms.forEach((room, i) => {
      for (const [k, id] of Object.entries(room.entities || {})) this._ids[`r${i}.${k}`] = id;
    });
    const off = collect(this._disabled || []);
    this._known = new Set([...Object.keys(this._ids), ...Object.keys(off)]);
    this._hint = Object.keys(off).filter((k) => out[k] && !this._ids[k]).map((k) => [out[k]].flat()[0]);
    if (this._registry !== this._hass.entities) this._loadDisabled();
  }

  // hass.entities leaves disabled entities out. Ask for them, to tell "disabled" from "this unit
  // does not have it".
  async _loadDisabled() {
    this._registry = this._hass.entities;
    try {
      this._disabled = (await this._hass.callWS({ type: "config/entity_registry/list" })).filter((e) => e.disabled_by);
    } catch (err) {
      return; // no hint then
    }
    if (!this._disabled.length) return;
    this._ids = undefined;
    this._refresh();
  }

  _refresh() {
    const width = this.clientWidth;
    const layout = this._config.layout || "auto";
    const tall = layout === "auto" ? width > 0 && width < 720 : layout === "tall";
    const fresh = !this._ids;
    if (fresh) this._resolve();
    if (fresh || tall !== this._tall) {
      this._tall = tall;
      this._build();
      this._update();
    }
  }

  _build() {
    this._t = TEXT[(this._config.language || this._hass.language || "en").slice(0, 2)] || TEXT.en;
    if (!this.shadowRoot) this.attachShadow({ mode: "open" });
    this.shadowRoot.innerHTML = `<style>${CSS}</style><ha-card><header><b></b><span class="chip" id="mode"></span><span class="chip" id="error"></span></header>` +
      drawing(this._tall, this._config.rooms.length, this._t, (key) => this._known.has(key)) + `<footer></footer></ha-card>`;
    this._v = {};
    this.shadowRoot.querySelectorAll("[data-v]").forEach((el) => (this._v[el.dataset.v] = el));
    this.shadowRoot.querySelector("header b").textContent = this._config.title || this._config.outdoor;
    this.shadowRoot.querySelectorAll("[data-more]").forEach((el) => {
      const id = this._ids[el.dataset.more];
      if (!id) return;
      el.classList.add("link");
      el.setAttribute("tabindex", "0");
      el.setAttribute("role", "button");
      const open = (ev) => {
        ev.stopPropagation();
        this.dispatchEvent(new CustomEvent("hass-more-info", { bubbles: true, composed: true, detail: { entityId: id } }));
      };
      el.addEventListener("click", open);
      el.addEventListener("keydown", (ev) => (ev.key === "Enter" || ev.key === " ") && (ev.preventDefault(), open(ev)));
    });
  }

  _state(key) { return this._hass.states[this._ids[key]]; }
  _on(key) { const s = this._state(key); return usable(s) ? s.state === "on" : undefined; }
  _text(key, value) { if (this._v[key] && this._v[key].textContent !== value) this._v[key].textContent = value; }
  _show(key) {
    const s = this._state(key);
    // An entity without a value while the bridge is online: the unit has no such sensor
    this._v[key]?.closest(".tag")?.classList.toggle("none", s?.state === "unknown");
    this._text(key, usable(s) ? this._hass.formatEntityState(s) : "–");
  }

  _update() {
    const t = this._t, root = this.shadowRoot, rooms = this._config.rooms;
    const $ = (q) => root.querySelector(q);

    // What the system does
    const climates = rooms.map((_, i) => this._state(`r${i}.climate`));
    const modes = climates.map((c) => (usable(c) ? c.state : "off"));
    const freq = num(this._state("frequency"));
    const watts = num(this._state("power"));
    const running = Number.isFinite(freq) ? freq > 0 : watts > 60; // Power lags by up to a minute
    const wantsCool = modes.some((m) => m === "cool" || m === "dry") || climates.some((c) => c?.attributes.hvac_action === "cooling");
    const wantsHeat = modes.includes("heat");
    const valve = this._on("valve4"); // energised while heating
    // Non-NASA units do not report defrosting: it is the valve in the cooling position while heating
    const defrost = running && (rooms.some((_, i) => this._on(`r${i}.defrosting`)) || (valve === false && wantsHeat && !wantsCool));
    const heating = !defrost && (valve ?? !wantsCool);
    const alive = ["power", "valve4", "air", "frequency"].some((k) => usable(this._state(k)));

    $("ha-card").className = (alive ? "" : "dead ") + (heating ? "heating" : "cooling");
    const mode = $("#mode");
    mode.className = "chip " + (!alive ? "bad" : !running ? "" : defrost ? "defrost" : heating ? "heat" : "cool");
    mode.textContent = !alive ? t.noData : !running ? t.standby : defrost ? t.defrost : heating ? t.heating : t.cooling;
    const code = num(this._state("errorCode"));
    const bad = this._on("error") || code > 0;
    const error = $("#error");
    error.hidden = !alive || (this._on("error") === undefined && !Number.isFinite(code));
    error.className = "chip" + (bad ? " bad" : "");
    error.textContent = bad ? `${t.error}${code > 0 ? " " + code : ""}` : t.ok;

    // Outdoor unit
    for (const k of ["power", "air", "current", "voltage", "request", "fan", "discharge", "coil", "sump", "defrosts", "frequency"]) this._show(k);
    const energy = this._state("energy"), kwh = num(energy);
    this._text("energy", Number.isFinite(kwh) ? `${this._number(kwh, kwh < 100 ? 1 : 0)} ${energy.attributes.unit_of_measurement || ""}` : "–");
    const aim = this._state("targetFrequency");
    this._text("targetFrequency", usable(aim) ? `${t.target} ${this._hass.formatEntityState(aim)}` : "");
    this._text("model", this._config.model || "");
    $(".compressor").classList.toggle("on", running);
    this._spin("outdoor", num(this._state("fan")), running && !defrost);
    this._coil("outdoor", running && (heating ? "cold" : "hot"));

    // Pipes are drawn in the direction of heating, except discharge and suction, which never turn.
    const flow = (id, medium, on, trickle) => {
      $(`[data-pipe="${id}"]`).setAttribute("class", "pipe" + (on ? ` run ${medium}${trickle ? " trickle" : ""}${heating || id === "discharge" || id === "suction" ? "" : " reverse"}` : ""));
      root.querySelectorAll(`[data-dot="${id}"]`).forEach((dot) => dot.setAttribute("class", "dot" + (on ? " " + medium : "")));
    };
    flow("discharge", "hot", running);
    flow("suction", "suction", running);
    flow("coil", heating ? "suction" : "hot", running);
    flow("gasMain", heating ? "hot" : "suction", running);
    // Heating: the port valves expand the liquid, so the main line to the outdoor coil is cold.
    // Cooling: it is warm liquid up to the port valves, and cold from there to the rooms.
    flow("liquidMain", heating ? "cold" : "warm", running);

    rooms.forEach((room, i) => {
      const r = `r${i}.`, p = PORTS[i], climate = climates[i], found = Boolean(this._ids[r + "climate"] || this._ids[r + "temperature"]);
      for (const k of ["temperature", "pipeIn", "pipeOut", "fan", "request", "power"]) this._show(r + k);
      for (const k of [`valve${p}`, `gas${p}`, `liquid${p}`]) this._show(k);
      const steps = num(this._state(`valve${p}`));
      const request = num(this._state(r + "request"));
      const demand = this._on(r + "demand");
      const on = modes[i] !== "off";
      // A room without any of these figures counts as working
      const active = on && (request > 0 || (demand ?? (Number.isFinite(steps) ? steps > 100 : !Number.isFinite(request))));
      const open = running && !(steps === 0);
      flow(`gas${i}`, heating ? "hot" : "suction", open, !active);
      flow(`liquidRoom${i}`, heating ? "warm" : "cold", open, !active);
      flow(`liquidHead${i}`, heating ? "cold" : "warm", open, !active);
      $(`[data-eev="${i}"]`).classList.toggle("open", open && active);
      this._coil(i, open && active && (heating ? "hot" : "cold"));
      this._spin(i, num(this._state(r + "fan")), on);

      this._text(r + "name", room.name || room.device);
      const set = climate?.attributes.temperature;
      this._text(r + "set", usable(climate) && on && set != null ? `${t.set} ${this._number(set)} °C` : "");
      const m = modes[i];
      const status = !found ? t.missing : !usable(climate) ? "" : !on ? t.off : defrost ? t.defrost : m === "fan_only" ? t.fan
        : !active ? t.idle : !running ? t.waits : m === "dry" ? t.dries : heating ? t.heats : t.cools;
      this._text(r + "status", status);
      this._v[r + "status"].setAttribute("class", "status" + (active && running && !defrost ? (heating ? " heat" : " cool") : ""));
      const preset = climate?.attributes.preset_mode;
      this._text(r + "flags", [(this._on(r + "windFree") || preset === "WindFree") && "WindFree", (this._on(r + "quiet") || preset === "Quiet") && t.quiet,
        preset === "Fast" && t.fast, this._on(r + "filter") && t.filter].filter(Boolean).join(" · "));
      $(`[data-room="${i}"]`).setAttribute("class", on ? "" : "off");
    });

    $("footer").textContent = this._config.hints !== false && alive && this._hint.length ? t.hint + this._hint.join(", ") + "." : "";
  }

  _number(v, digits = 1) { return new Intl.NumberFormat(this._hass.language || "en", { maximumFractionDigits: digits }).format(v); }
  _coil(key, cls) { this.shadowRoot.querySelector(`[data-coil="${key}"]`).setAttribute("class", "coil" + (cls ? " " + cls : "")); }
  _spin(key, rpm, assumed) {
    const el = this.shadowRoot.querySelector(`[data-fan="${key}"]`);
    const spins = Number.isFinite(rpm) ? rpm > 0 : assumed;
    el.classList.toggle("spin", Boolean(spins));
    // Slowed down to stay readable: 600 rpm is one turn in 1.5 s. Kept in steps, since a new
    // duration makes the blades jump.
    const turn = Number.isFinite(rpm) && rpm > 0 ? Math.min(4, Math.max(0.8, Math.round((900 / rpm) * 5) / 5)) : 2;
    el.style.setProperty("--turn", `${turn}s`);
  }
}

if (!customElements.get("samsung-hvac-card")) customElements.define("samsung-hvac-card", SamsungHvacCard);
window.customCards = window.customCards || [];
if (!window.customCards.some((c) => c.type === "samsung-hvac-card"))
  window.customCards.push({ type: "samsung-hvac-card", name: "Samsung HVAC Local", description: "Live refrigerant circuit of a single or multi-split air conditioner" });
