import esphome.codegen as cg
from esphome.components import text_sensor
import esphome.config_validation as cv

from . import CONF_STAGG_EKG_ID, HUB_SCHEMA
from .sensor import CONF_HOLD_REMAINING, CONF_STOPWATCH

DEPENDENCIES = ["stagg_ekg"]

# The same values as the sensors, written like a clock: 5:44, 1:00:00, or Off
CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {
        cv.Optional(CONF_HOLD_REMAINING): text_sensor.text_sensor_schema(
            icon="mdi:timer-sand"
        ),
        cv.Optional(CONF_STOPWATCH): text_sensor.text_sensor_schema(
            icon="mdi:timer-outline"
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_STAGG_EKG_ID])
    for key in (CONF_HOLD_REMAINING, CONF_STOPWATCH):
        if conf := config.get(key):
            var = await text_sensor.new_text_sensor(conf)
            cg.add(getattr(hub, f"set_{key}_text_sensor")(var))
