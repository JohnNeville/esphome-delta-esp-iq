# Delta Touch2O VoiceIQ Replacement

ESPHome firmware that replaces Delta's discontinued VoiceIQ module on a Delta
Touch2O kitchen faucet, using a Seeed XIAO ESP32-C5. There is no VoiceIQ
module in this setup at all - the ESP32 talks directly to the faucet's
Touch2O control board over the same RJ45 harness the VoiceIQ module used,
taking over its role (open/close commands, heartbeat, status feedback).

## Background

Delta's cloud-based VoiceIQ service was killed off, bricking voice/app
control of these faucets while leaving the physical touch sensor working
(the Touch2O module handles touch input and the solenoid locally; VoiceIQ
only added remote control on top of it). The protocol between the two
modules was reverse-engineered by the community - see the
[Hubitat community thread](https://community.hubitat.com/t/delta-voiceiq-integration-killed/158256)
- and `Touch2O_Controller_HE_ESP32Mini.ino` in this repo is a verified working
Arduino/SmartThings sketch from that effort. This project ports that
protocol to ESPHome/Home Assistant and targets the XIAO ESP32-C5 instead of
a classic ESP32 dev board.

## Hardware

- Seeed Studio XIAO ESP32-C5
- Mini-360 buck converter (trimmed to 5.0-5.1V output)
- RJ45 female breakout board (screw terminal), connected to the faucet's
  existing RJ45 harness

The XIAO has no wide-range VIN like a typical ESP32 dev board - only a
regulated 5V pad - so the Mini-360 must be trimmed to ~5V before connecting
it, not left at 9V/12V.

## Pin mapping (RJ45 -> XIAO)

| Pin | Function | XIAO pin | Notes |
|---|---|---|---|
| 1 | 9V | Mini-360 input | Powers the XIAO via the 5V pad after step-down |
| 2 | ??? unknown | not wired | Unused in the reference sketch |
| 3 | Tx: faucet's status report | D7 / GPIO12 (UART RX) | |
| 4 | VoiceIQ Enable | not wired | Reads 3.3V at idle on its own; never driven or read by this firmware and the faucet still works |
| 5 | GND | common ground | Connected to ground (directly or through Mini-360) - a missing direct ground reference was the cause of one "no RX at all" issue during bring-up |
| 6 | Rx: command into the faucet | D6 / GPIO11 (UART TX) | |
| 7 | Request_IN / Acknowledge_OUT (handshake) | D3 / GPIO7 | Open-drain output with internal pull-up, idle HIGH |
| 8 | Not used | | |

## Protocol

Confirmed from the reference sketch:

- UART, 9600 baud, 8N1
- Before sending any command, pulse the handshake line LOW for 500us, back
  HIGH, wait 200us, then write the command bytes
- Heartbeat sent automatically every 5 seconds when no command is pending:
  `AA 06 09 00 00 15 00 00 FF 67`
- Open valve: `AA 06 82 02 00 15 00 00 FE 34`
- Close valve: `AA 06 82 00 00 15 00 00 7D 70`
- Status reply, valve opened: `AA 03 82 02 00 42 D5`
- Status reply, valve closed: `AA 03 82 00 00 20 B3`

Status replies appear to be event-driven (sent when the valve state actually
changes, whether from a command or a manual touch), not a response to every
heartbeat.

## Project structure

- `delta_touch_voiceiq.yaml` - main ESPHome config
- `includes/components/touch2o_valve/` - custom ESPHome external component
  implementing the protocol above as a `switch` platform (`touch2o_valve`).
  It owns the UART and the handshake GPIO, sends the heartbeat/open/close
  packets, and parses incoming status packets to publish the switch's real
  state (not just the commanded state - it waits for the faucet's own
  confirmation).
- `Touch2O_Controller_HE_ESP32Mini.ino` - original reference sketch the
  protocol was ported from
- `secrets.yaml` - WiFi/API/OTA credentials (not meant to be committed/shared)

## Entities

- `Kitchen Faucet Valve` (switch) - open/close the faucet; reflects the
  faucet's actual reported state, with feedback latency
- `Faucet Calibration Volume` (number, fl oz) - there's no flow sensor on
  this faucet, so poured volume is estimated from a calibrated flow rate.
  Run the calibration button, measure what actually came out, enter it here.
- `Faucet Run Calibration Test Pour` (button) - opens the valve for a fixed
  duration (`calibration_pour_seconds` substitution, default 10s) and closes
  it again, so you can measure the output volume for calibration
- `Faucet Pour 8 fl oz` (button) - pours 8 fl oz using the shared
  `pour_floz_script` below

The fixed-amount buttons and the `pour_floz` Home Assistant action share one
ESPHome `script:` (`pour_floz_script`), so the actual pour-time math only
exists in one place. It opens the valve for
`(amount_floz / calibration_volume) * calibration_pour_seconds` and does
nothing (just logs) if the amount is invalid or calibration volume is 0.

This is a time-based estimate with no closed-loop feedback, so accuracy will
drift with water pressure changes elsewhere in the house.

## Pouring an arbitrary amount from Home Assistant

The device exposes a native Home Assistant action, `esphome.delta_touch_voiceiq_pour_floz`,
taking a single `amount_floz` (float) parameter. Call it directly from
Developer Tools -> Actions, from an automation, or wrap it in a Home
Assistant script (outside this repo, e.g. in HA's `scripts.yaml` or via the
UI) if you want a dashboard control for an arbitrary amount:

```yaml
pour_water:
  alias: Pour water from kitchen faucet
  fields:
    amount_floz:
      selector:
        number:
          min: 0.5
          max: 64
          step: 0.5
          unit_of_measurement: fl oz
  sequence:
    - action: esphome.delta_touch_voiceiq_pour_floz
      data:
        amount_floz: "{{ amount_floz }}"
```

## Testing notes

- `esphome config` only validates YAML/schema - it does not catch C++ errors
  in the custom component. Use `esphome compile` to check the actual build.
- Before wiring to the real faucet, a TX-RX loopback test (jumper D6 to D7)
  is a cheap way to confirm the UART/parsing logic works without any faucet
  risk - toggling the switch or waiting for a heartbeat should produce
  matching `TX packet` / `RX packet` log lines.
- Once wired to the real faucet, confirm `Faucet reports valve OPEN/CLOSED`
  log lines appear both from manual touch and from the HA switch before
  trusting it for real use.
- A handheld scope (even single-channel, no protocol decode) is useful for
  confirming the handshake pulse and UART signal timing/integrity
  independently of the firmware logs.
