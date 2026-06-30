# About

ESPHome firmware that replaces Delta's discontinued VoiceIQ module on a Delta
Touch2O kitchen faucet, using a Seeed XIAO ESP32-C5. The ESP32 talks directly
to the faucet's Touch2O control board over the same RJ45 harness the VoiceIQ
module used, taking over open/close commands, heartbeat, and status feedback.

See the [repository README](https://github.com/JohnNeville/esphome-delta-esp-iq)
for hardware, wiring, and protocol details.

# Installation

You can use the button below to install the pre-built firmware directly to your device via USB from the browser.

<esp-web-install-button manifest="firmware/delta-touch-voiceiq.manifest.json"></esp-web-install-button>

<script type="module" src="https://unpkg.com/esp-web-tools@10/dist/web/install-button.js?module"></script>
