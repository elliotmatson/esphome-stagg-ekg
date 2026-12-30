"""
ESPHome external component for the original (non-Bluetooth) Fellow Stagg EKG
kettle, over the unused "bluetooth" connector on its display board.

This is a hub component: declare it once under the `stagg_ekg:` key, then
attach the `water_heater`, `sensor`, `binary_sensor`, `switch` and `select`
platforms you want.
"""

import re

import esphome.codegen as cg
from esphome.components import uart
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_OFFSET

CODEOWNERS = ["@elliotmatson"]
DEPENDENCIES = ["uart"]
MULTI_CONF = False

CONF_STAGG_EKG_ID = "stagg_ekg_id"
CONF_RESTORE_TARGET = "restore_target"
CONF_FILL_CALIBRATION = "fill_calibration"
CONF_HEAT = "heat"
CONF_LOW_WATER_SHUTOFF = "low_water_shutoff"
CONF_RISE_LIMIT = "rise_limit"

stagg_ekg_ns = cg.esphome_ns.namespace("stagg_ekg")
StaggEKG = stagg_ekg_ns.class_("StaggEKG", cg.Component, uart.UARTDevice)


def heating_rate(value):
    """A rate such as "3 °F/s" or "1.7 °C/s", returned in °F/s."""
    match = re.fullmatch(r"(\d+(?:\.\d+)?)\s*°?\s*([CF])/s", cv.string(value).strip())
    if match is None:
        raise cv.Invalid("Expected a rate with its unit, such as 3 °F/s or 1.7 °C/s")
    rate = float(match[1]) * (1.8 if match[2] == "C" else 1)
    # 300 g peaks at 2.4 °F/s, so a lower limit would trip on normal use
    if not 1.5 <= rate <= 6:
        raise cv.Invalid("Must be between 1.5 and 6 °F/s (0.84 and 3.3 °C/s)")
    return rate


def low_water_shutoff(value):
    """`low_water_shutoff:` by itself is enough to turn it on."""
    return LOW_WATER_SCHEMA({} if value is None else value)


# Nearly empty measured 4.4-5.0 °F/s, 300 g at most 2.4 °F/s
LOW_WATER_SCHEMA = cv.Schema(
    {cv.Optional(CONF_RISE_LIMIT, default="3 °F/s"): heating_rate}
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(StaggEKG),
            cv.Optional(CONF_RESTORE_TARGET, default=True): cv.boolean,
            cv.Optional(CONF_LOW_WATER_SHUTOFF): low_water_shutoff,
            # grams = heat / (heating rate in F per second) + offset
            cv.Optional(CONF_FILL_CALIBRATION): cv.Schema(
                {
                    cv.Required(CONF_HEAT): cv.positive_not_null_float,
                    cv.Optional(CONF_OFFSET, default=0): cv.float_,
                }
            ),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(uart.UART_DEVICE_SCHEMA)
)

FINAL_VALIDATE_SCHEMA = uart.final_validate_device_schema(
    "stagg_ekg",
    baud_rate=9600,
    require_tx=True,
    require_rx=True,
    data_bits=8,
    parity="NONE",
    stop_bits=1,
)

HUB_SCHEMA = cv.Schema({cv.GenerateID(CONF_STAGG_EKG_ID): cv.use_id(StaggEKG)})


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    cg.add(var.set_restore_target(config[CONF_RESTORE_TARGET]))
    if low_water := config.get(CONF_LOW_WATER_SHUTOFF):
        cg.add(var.set_low_water_shutoff(low_water[CONF_RISE_LIMIT]))
    if calibration := config.get(CONF_FILL_CALIBRATION):
        cg.add(
            var.set_fill_calibration(calibration[CONF_HEAT], calibration[CONF_OFFSET])
        )
