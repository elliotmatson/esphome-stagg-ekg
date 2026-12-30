import esphome.codegen as cg
from esphome.components import switch
from esphome.components.stagg_ekg import CONF_STAGG_EKG_ID, HUB_SCHEMA, StaggEKG
import esphome.config_validation as cv
from esphome.const import ENTITY_CATEGORY_CONFIG

DEPENDENCIES = ["esp32", "stagg_ekg"]
AUTO_LOAD = ["esp32_ble_server"]

stagg_ekg_plus_ns = cg.esphome_ns.namespace("stagg_ekg_plus")
StaggEKGPlus = stagg_ekg_plus_ns.class_(
    "StaggEKGPlus", switch.Switch, cg.Component, cg.Parented.template(StaggEKG)
)

CONFIG_SCHEMA = (
    switch.switch_schema(
        StaggEKGPlus,
        icon="mdi:bluetooth",
        entity_category=ENTITY_CATEGORY_CONFIG,
        default_restore_mode="RESTORE_DEFAULT_OFF",
    )
    .extend(HUB_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await switch.new_switch(config)
    await cg.register_component(var, config)
    await cg.register_parented(var, config[CONF_STAGG_EKG_ID])
