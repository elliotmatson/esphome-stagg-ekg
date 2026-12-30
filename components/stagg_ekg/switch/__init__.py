import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv

from .. import CONF_STAGG_EKG_ID, HUB_SCHEMA, StaggEKG, stagg_ekg_ns

DEPENDENCIES = ["stagg_ekg"]

CONF_POWER = "power"

PowerSwitch = stagg_ekg_ns.class_(
    "PowerSwitch",
    switch.Switch,
    cg.Component,
    cg.Parented.template(StaggEKG),
)

CONFIG_SCHEMA = HUB_SCHEMA.extend(
    {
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
    if conf := config.get(CONF_POWER):
        var = await switch.new_switch(conf)
        await cg.register_component(var, conf)
        await cg.register_parented(var, config[CONF_STAGG_EKG_ID])
