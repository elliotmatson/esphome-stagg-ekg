import esphome.codegen as cg
from esphome.components import number
import esphome.config_validation as cv
from esphome.const import (
    CONF_INITIAL_VALUE,
    CONF_UNIT_OF_MEASUREMENT,
    ENTITY_CATEGORY_CONFIG,
)

from .. import CONF_STAGG_EKG_ID, HUB_SCHEMA, StaggEKG, stagg_ekg_ns
from ..sensor import RATE_UNITS, UNIT_CELSIUS_PER_SECOND

DEPENDENCIES = ["stagg_ekg"]

CONF_LOW_WATER_RISE_LIMIT = "low_water_rise_limit"

LowWaterRiseLimitNumber = stagg_ekg_ns.class_(
    "LowWaterRiseLimitNumber",
    number.Number,
    cg.Component,
    cg.Parented.template(StaggEKG),
)

# min, max, step, default. Nearly empty measured 4.4-5.0 °F/s, 500 g measured 1.1-1.4 °F/s.
RANGES = {
    UNIT_CELSIUS_PER_SECOND: (0.8, 3.4, 0.1, 1.7),
    "°F/s": (1.5, 6.0, 0.25, 3.0),
}


def _check_initial_value(config):
    low, high, _, default = RANGES[config[CONF_UNIT_OF_MEASUREMENT]]
    value = config.setdefault(CONF_INITIAL_VALUE, default)
    if not low <= value <= high:
        raise cv.Invalid(
            f"initial_value must be between {low} and {high}",
            path=[CONF_INITIAL_VALUE],
        )
    return config


CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {
        cv.Optional(CONF_LOW_WATER_RISE_LIMIT): cv.All(
            number.number_schema(
                LowWaterRiseLimitNumber,
                icon="mdi:thermometer-chevron-up",
                entity_category=ENTITY_CATEGORY_CONFIG,
            )
            .extend(
                {
                    cv.Optional(
                        CONF_UNIT_OF_MEASUREMENT, default=UNIT_CELSIUS_PER_SECOND
                    ): cv.one_of(*RATE_UNITS),
                    cv.Optional(CONF_INITIAL_VALUE): cv.float_,
                }
            )
            .extend(cv.COMPONENT_SCHEMA),
            _check_initial_value,
        ),
    }
)


async def to_code(config):
    if conf := config.get(CONF_LOW_WATER_RISE_LIMIT):
        unit = conf[CONF_UNIT_OF_MEASUREMENT]
        low, high, step, _ = RANGES[unit]
        var = await number.new_number(conf, min_value=low, max_value=high, step=step)
        await cg.register_component(var, conf)
        await cg.register_parented(var, config[CONF_STAGG_EKG_ID])
        cg.add(var.set_initial_value(conf[CONF_INITIAL_VALUE]))
        cg.add(var.set_celsius(unit == UNIT_CELSIUS_PER_SECOND))
