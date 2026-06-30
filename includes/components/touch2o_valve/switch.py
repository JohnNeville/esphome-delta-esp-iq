import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import switch, uart

DEPENDENCIES = ["uart"]

touch2o_valve_ns = cg.esphome_ns.namespace("touch2o_valve")
Touch2OValve = touch2o_valve_ns.class_(
    "Touch2OValve", switch.Switch, cg.Component, uart.UARTDevice
)

CONF_HANDSHAKE_PIN = "handshake_pin"

CONFIG_SCHEMA = (
    switch.switch_schema(Touch2OValve)
    .extend(
        {
            cv.Required(CONF_HANDSHAKE_PIN): pins.gpio_output_pin_schema,
        }
    )
    .extend(uart.UART_DEVICE_SCHEMA)
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await switch.new_switch(config)
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)

    pin = await cg.gpio_pin_expression(config[CONF_HANDSHAKE_PIN])
    cg.add(var.set_handshake_pin(pin))
