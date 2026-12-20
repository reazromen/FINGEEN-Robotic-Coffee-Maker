# FINGEEN Robotic Coffee Maker — initial deployment

- Repository fork: https://github.com/reazromen/FINGEEN-Robotic-Coffee-Maker
- Dashboard: https://ops.reazromen.com/vending/
- Edge authentication: Authelia forward-auth, no public bypass
- Device API / live telemetry: not deployed yet
- ESP32-S3 scaffold: `fingeen-esp32s3/`
- Upstream reference: OpenColibri, MIT license, classic ESP32/Necta-specific

The first dashboard deployment is intentionally read-only and displays planned/configuration status only. The ESP32-S3 scaffold has no actuator GPIO map or enabled outputs. Hardware commissioning and firmware build/flash are separate gates.
