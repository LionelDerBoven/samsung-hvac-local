"""Samsung HVAC Local: helpers for the bridge packages (see ../../esphome/).

Loaded by esphome/samsung-hvac-bridge.yaml through external_components, so a bridge
built from the remote packages needs no local checkout of this repository.

- energy_split.h: power split per indoor unit, used by the lambdas of
  esphome/extras/energy-split.yaml (headers of a loaded component are included in
  every lambda).
- non_nasa.h: values of non-NASA systems that samsung_ac does not publish, used by
  esphome/units/*-non-nasa.yaml.
- energy_counter.h: energy total that follows the outdoor unit's own coarse counter
  where it has one, used by esphome/units/outdoor-non-nasa.yaml.
- web/app.js: the optional web UI. With ``web_ui: true`` it becomes the
  ``js_include`` of ``web_server``, read from this component's directory instead of
  a path relative to the user's config.
"""

from pathlib import Path

import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.const import CONF_JS_INCLUDE

CONF_WEB_UI = "web_ui"
WEB_UI_JS = Path(__file__).parent / "web" / "app.js"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_WEB_UI, default=False): cv.boolean,
    }
)


def _final_validate(config):
    if not config[CONF_WEB_UI]:
        return config
    full = fv.full_config.get()
    web = full.get("web_server")
    if web is None:
        raise cv.Invalid("hvac_local web_ui: true needs a web_server (see esphome/extras/web-ui.yaml)")
    if CONF_JS_INCLUDE in web:
        raise cv.Invalid("hvac_local web_ui: true sets web_server js_include itself; remove it from web_server")
    # An absolute path: web_server resolves js_include relative to the config directory,
    # and joining an absolute path keeps it as is.
    web[CONF_JS_INCLUDE] = WEB_UI_JS
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    pass
