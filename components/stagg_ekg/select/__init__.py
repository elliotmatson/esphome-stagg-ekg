import esphome.codegen as cg
from esphome.components import select
import esphome.config_validation as cv

from .. import CONF_STAGG_EKG_ID, HUB_SCHEMA, StaggEKG, stagg_ekg_ns

DEPENDENCIES = ["stagg_ekg"]

CONF_PRESETS = "presets"
CUSTOM = "Custom"  # shown when the target isn't one of the presets

PresetSelect = stagg_ekg_ns.class_(
    "PresetSelect", select.Select, cg.Component, cg.Parented.template(StaggEKG)
)


def _presets(value):
    presets = cv.Schema({cv.string_strict: cv.temperature})(value)
    if not presets:
        raise cv.Invalid("Add at least one preset")
    seen = {}
    for name, celsius in presets.items():
        if name == CUSTOM:
            raise cv.Invalid(f"'{CUSTOM}' is reserved", path=[name])
        fahrenheit = round(celsius * 1.8 + 32)
        if not 104 <= fahrenheit <= 212:
            raise cv.Invalid("The kettle takes 40-100 °C (104-212 °F)", path=[name])
        if fahrenheit in seen:
            raise cv.Invalid(f"Same temperature as '{seen[fahrenheit]}'", path=[name])
        seen[fahrenheit] = name
    return presets


CONFIG_SCHEMA = (
    select.select_schema(PresetSelect, icon="mdi:coffee")
    .extend({cv.Required(CONF_PRESETS): _presets})
    .extend(HUB_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    presets = config[CONF_PRESETS]
    var = await select.new_select(config, options=[*presets, CUSTOM])
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_STAGG_EKG_ID])
    cg.add(var.set_temperatures([round(c * 1.8 + 32) for c in presets.values()]))
