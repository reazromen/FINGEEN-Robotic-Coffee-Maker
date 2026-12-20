# FINGEEN Control Plane API Contract (Proposal)

This document is a proposed contract, not an implemented or enabled API. The dashboard currently makes no network calls.

## Core principles

1. Backend is authoritative for device identity, permissions, configuration, firmware releases and order state.
2. ESP32-S3 devices authenticate with per-device credentials or client certificates; never use a fleet-wide shared secret.
3. Telemetry is read-only. Commands use a separate audited API and explicit interlocks.
4. A device must fail safe on loss of network, invalid command, watchdog or thermal fault.
5. No actuator command is exposed until the hardware emergency-stop chain, temperature cut-out, motor limits and power isolation have been verified.

## Proposed REST endpoints

| Method | Path | Purpose |
|---|---|---|
| GET | /vending-api/v1/fleet/summary | Fleet counts and health summary |
| GET | /vending-api/v1/devices | Registered machine list |
| POST | /vending-api/v1/devices/enroll | Create one-time enrollment claim |
| GET | /vending-api/v1/devices/{deviceId} | Device identity and health |
| GET | /vending-api/v1/devices/{deviceId}/telemetry | Latest sensor readings |
| GET | /vending-api/v1/devices/{deviceId}/events | Audited device events |
| GET | /vending-api/v1/releases | Signed release library |
| POST | /vending-api/v1/releases | Register a built and signed artifact |
| POST | /vending-api/v1/rollouts | Create an approved staged OTA campaign |
| GET | /vending-api/v1/rollouts/{rolloutId} | Rollout status and device results |
| GET | /vending-api/v1/devices/{deviceId}/config | Read effective device configuration |
| PUT | /vending-api/v1/devices/{deviceId}/config | Versioned configuration update |

## Proposed telemetry envelope

```json
{
  "schema": "fingeen.telemetry.v1",
  "device_id": "FGM-COFFEE-001",
  "boot_id": "unique-boot-id",
  "sequence": 1042,
  "firmware": "0.1.0",
  "timestamp": "2026-12-20T12:00:00Z",
  "sensors": {
    "boiler_temperature_c": null,
    "water_level_pct": null,
    "supply_voltage_v": null,
    "cup_present": null
  },
  "subsystems": {
    "payment_validator": "not_commissioned",
    "robot_arm": "not_commissioned",
    "coffee_dispenser": "not_commissioned",
    "emergency_stop": "unknown"
  },
  "safety": {
    "state": "uncommissioned",
    "actuator_outputs_enabled": false
  }
}
```

## OTA requirements

- Build reproducible firmware artifacts for the exact board profile.
- Include device family, hardware revision, ESP-IDF target, flash/partition compatibility, semantic version, minimum bootloader, SHA-256 digest and release notes.
- Sign manifests and binaries using a protected release key; private keys must never be stored on the device dashboard or in browser storage.
- Device verifies signature, target compatibility, image hash and anti-rollback version before writing the inactive OTA slot.
- Require health confirmation after reboot and retain a known-good rollback image.
- Use canary rollout first; stop automatically on elevated failure rates or health regressions.

## Command policy

Do not use the control plane to bypass firmware safety checks. Any future service command must be allow-listed, time-limited, authenticated, idempotent, audited and guarded by device-side checks. Heater and pump testing must require independent hardware cut-outs and service-mode confirmation. Emergency stop must be a physical circuit and must not depend on a web dashboard.
