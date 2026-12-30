import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv
from esphome.const import (
    CONF_UNIT_OF_MEASUREMENT,
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_TEMPERATURE,
    STATE_CLASS_MEASUREMENT,
    UNIT_CELSIUS,
    UNIT_SECOND,
)

from . import CONF_STAGG_EKG_ID, HUB_SCHEMA

DEPENDENCIES = ["stagg_ekg"]

CONF_WATER_TEMPERATURE = "water_temperature"
CONF_HEATING_RATE = "heating_rate"
CONF_HOLD_REMAINING = "hold_remaining"
CONF_STOPWATCH = "stopwatch"

UNIT_CELSIUS_PER_SECOND = "°C/s"
UNIT_FAHRENHEIT_PER_SECOND = "°F/s"
RATE_UNITS = (UNIT_CELSIUS_PER_SECOND, UNIT_FAHRENHEIT_PER_SECOND)

SENSORS = (
    CONF_WATER_TEMPERATURE,
    CONF_HEATING_RATE,
    CONF_HOLD_REMAINING,
    CONF_STOPWATCH,
)

CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {
        cv.Optional(CONF_WATER_TEMPERATURE): sensor.sensor_schema(
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_TEMPERATURE,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_HEATING_RATE): sensor.sensor_schema(
            icon="mdi:thermometer-chevron-up",
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ).extend(
            {
                cv.Optional(
                    CONF_UNIT_OF_MEASUREMENT, default=UNIT_CELSIUS_PER_SECOND
                ): cv.one_of(*RATE_UNITS),
            }
        ),
        cv.Optional(CONF_HOLD_REMAINING): sensor.sensor_schema(
            unit_of_measurement=UNIT_SECOND,
            icon="mdi:timer-sand",
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_DURATION,
        ),
        cv.Optional(CONF_STOPWATCH): sensor.sensor_schema(
            unit_of_measurement=UNIT_SECOND,
            icon="mdi:timer-outline",
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_DURATION,
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_STAGG_EKG_ID])
    for key in SENSORS:
        if key in config:
            var = await sensor.new_sensor(config[key])
            cg.add(getattr(hub, f"set_{key}_sensor")(var))
    if CONF_HEATING_RATE in config:
        unit = config[CONF_HEATING_RATE][CONF_UNIT_OF_MEASUREMENT]
        cg.add(hub.set_heating_rate_in_celsius(unit == UNIT_CELSIUS_PER_SECOND))
