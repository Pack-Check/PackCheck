# Pull request review guidance

When reviewing a pull request, check for breaking changes and compatibility
regressions, especially in:

- REST endpoints, request/response fields, authentication, and authorization.
- MQTT topic names and message payloads shared by the ESP32 firmware and
  backend.
- WebSocket messages and frontend/backend integration behavior.
- Database entities, persisted data, and configuration/environment variables.
- Firmware behavior, hardware pins, provisioning, OTA updates, and stored
  device settings.

Report a breaking change when existing clients, devices, deployments, or stored
data may stop working or require a migration. Explain the affected contract,
the concrete impact, and any missing migration, compatibility layer, or
documentation. Do not label an intentional, documented change as a bug; verify
whether compatibility or migration steps are provided. Prioritize actionable
findings and do not speculate about breakage without evidence in the diff and
repository context.
