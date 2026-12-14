#pragma once

#include "core/json.hpp"
#include <string>

// CF fork: the Collins Family integrations (Ring doorbell, picker, button mappings, Govee later).
// Settings live in <dataRoot>/cf-integrations.json (JsonFile, with its .last-good copy).
// The daemon only stores and reports them: the doorbell notifier on mxlinux reads GET /api/cf at
// each ring and keeps enforcing "never turns the TV on" (pop-up only while the power state is
// Active). Nothing here launches or powers anything.
namespace nativetv {
namespace daemon {

// Defaults, the stored values laid over them, plus read-only status (relay probe, mappings).
Json cfIntegrationsStatus(const std::string &dataRoot, const std::string &systemRoot);
// {"key": "ring.popupEnabled" | "ring.debounceSeconds", "value": ...}. Validates, saves, and
// returns the new status, or {"ok": false, "error": ...}.
Json cfIntegrationsSet(const std::string &dataRoot, const std::string &systemRoot, const Json &body);

} // namespace daemon
} // namespace nativetv
