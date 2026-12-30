"""
ESPHome external component for the original (non-Bluetooth) Fellow Stagg EKG
kettle, over the unused "bluetooth" connector on its display board.

This is a hub component: declare it once under the `stagg_ekg:` key, then
attach the `water_heater`, `sensor`, `binary_sensor`, `switch` and `number`
platforms you want.
"""

import esphome.codegen as cg
from esphome.components import uart
import esphome.config_validation as cv
from esphome.const import CONF_ID

CODEOWNERS = ["@elliotmatson"]
DEPENDENCIES = ["uart"]
MULTI_CONF = False

CONF_STAGG_EKG_ID = "stagg_ekg_id"
CONF_RESTORE_TARGET = "restore_target"

stagg_ekg_ns = cg.esphome_ns.namespace("stagg_ekg")
StaggEKG = stagg_ekg_ns.class_("StaggEKG", cg.Component, uart.UARTDevice)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(StaggEKG),
            cv.Optional(CONF_RESTORE_TARGET, default=True): cv.boolean,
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
