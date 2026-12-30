import esphome.codegen as cg
from esphome.components import water_heater
import esphome.config_validation as cv
from esphome.const import CONF_ID

from .. import CONF_STAGG_EKG_ID, HUB_SCHEMA, StaggEKG, stagg_ekg_ns

DEPENDENCIES = ["stagg_ekg"]

StaggWaterHeater = stagg_ekg_ns.class_(
    "StaggWaterHeater",
    water_heater.WaterHeater,
    cg.Component,
    cg.Parented.template(StaggEKG),
)

CONFIG_SCHEMA = (
    water_heater.water_heater_schema(
        StaggWaterHeater, icon="mdi:kettle", temperature_unit=True
    )
    .extend(HUB_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_STAGG_EKG_ID])
    await water_heater.register_water_heater(var, config)
