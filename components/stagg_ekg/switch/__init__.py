import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_CONFIG

from .. import CONF_STAGG_EKG_ID, HUB_SCHEMA, StaggEKG, stagg_ekg_ns

DEPENDENCIES = ["stagg_ekg"]

CONF_LOW_WATER_SHUTOFF = "low_water_shutoff"
CONF_POWER = "power"

LowWaterShutoffSwitch = stagg_ekg_ns.class_(
    "LowWaterShutoffSwitch",
    switch.Switch,
    cg.Component,
    cg.Parented.template(StaggEKG),
)

PowerSwitch = stagg_ekg_ns.class_(
    "PowerSwitch",
    switch.Switch,
    cg.Component,
    cg.Parented.template(StaggEKG),
)

CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {
        cv.Optional(CONF_LOW_WATER_SHUTOFF): switch.switch_schema(
            LowWaterShutoffSwitch,
            icon="mdi:shield-check",
            entity_category=ENTITY_CATEGORY_CONFIG,
            default_restore_mode="RESTORE_DEFAULT_ON",
        ).extend(cv.COMPONENT_SCHEMA),
        # Never restored, whatever restore_mode says: see power_switch.h
        cv.Optional(CONF_POWER): switch.switch_schema(
            PowerSwitch,
            icon="mdi:kettle",
            block_inverted=True,
            default_restore_mode="DISABLED",
        ).extend(cv.COMPONENT_SCHEMA),
    }
)


async def to_code(config):
    for key in (CONF_LOW_WATER_SHUTOFF, CONF_POWER):
        if conf := config.get(key):
            var = await switch.new_switch(conf)
            await cg.register_component(var, conf)
            await cg.register_parented(var, config[CONF_STAGG_EKG_ID])
