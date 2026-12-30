import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import (
    DEVICE_CLASS_CONNECTIVITY,
    DEVICE_CLASS_PROBLEM,
    DEVICE_CLASS_RUNNING,
    ENTITY_CATEGORY_DIAGNOSTIC,
)

from . import CONF_STAGG_EKG_ID, HUB_SCHEMA

DEPENDENCIES = ["stagg_ekg"]

BINARY_SENSORS = {
    "power": binary_sensor.binary_sensor_schema(device_class=DEVICE_CLASS_RUNNING),
    "hold": binary_sensor.binary_sensor_schema(icon="mdi:thermometer-lock"),
    "on_base": binary_sensor.binary_sensor_schema(icon="mdi:kettle"),
    "target_reached": binary_sensor.binary_sensor_schema(
        icon="mdi:thermometer-check"
    ),
    "low_water": binary_sensor.binary_sensor_schema(device_class=DEVICE_CLASS_PROBLEM),
    "link": binary_sensor.binary_sensor_schema(
        device_class=DEVICE_CLASS_CONNECTIVITY,
        entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
    ),
}

CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {cv.Optional(key): schema for key, schema in BINARY_SENSORS.items()}
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_STAGG_EKG_ID])
    for key in BINARY_SENSORS:
        if key in config:
            var = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(hub, f"set_{key}_binary_sensor")(var))
