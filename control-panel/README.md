# FINGEEN Firmware Control Panel

A lightweight, static operator console for the FINGEEN Robotic Coffee Maker firmware project.

## Source foundation

This console is added to the existing FINGEEN firmware fork of OpenColibri. The firmware source stays separate from the dashboard UI. OpenColibri is an ESP32 / ESP-IDF controller for a Necta Colibri machine; its board assumptions and actuator mapping are not automatically compatible with the FINGEEN ESP32-S3 prototype.

## Preview features

- Fleet overview and planned machine identity
- Device registry and enrollment UI
- Firmware baseline, release draft and OTA policy screens
- Telemetry placeholders for temperature, water, supply and actuator health
- Project event log and CSV export
- Local recipe drafts
- Configuration and safety boundary panels
- Responsive desktop and mobile layout

## Safety boundary

This is a static control-plane preview. It does not connect to an ESP32, MQTT broker, database, payment service or OTA service. It does not send commands to motors, heaters, pumps, valves or payment devices. Values are explicitly marked as unknown, not enrolled or no data.

Local drafts are stored in browser localStorage only. Selecting a firmware file inspects its filename in the browser; the file is not uploaded, signed, stored in a release registry or sent to a device.

## Intended deployment

Keep the customer ordering site at /vending/ unchanged. The firmware console has a separate target path:

https://ops.reazromen.com/vending/control/

The complete /vending/control/* path must remain behind the existing Ops Authelia authentication boundary. No public authentication bypass is required or appropriate.

## API integration plan

See api-contract.md. Connect the control plane to the FINGEEN backend only after device identity, telemetry schema, OTA manifest/signature format, rollback partitions and hardware safety interlocks are approved.

## Static hosting

Serve this directory as static files under /vending/control/ behind the authenticated Ops Caddy route. No Node server or frontend build step is required. The page uses relative CSS and JavaScript paths.

A GitHub commit alone does not deploy files to hserver. Production deployment requires copying these files to the hserver Ops static webroot and confirming the Caddy route and Authelia policy.

## Validation

GitHub Actions runs a static check for dashboard JavaScript syntax, required files and absence of active network/command transports. The workflow packages the static console as a short-lived build artifact. It does not deploy to hserver.
