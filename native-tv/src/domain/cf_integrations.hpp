#pragma once
#include "domain/models.hpp"
#include <vector>

namespace nativetv {
// Settings > CF Integrations: the rows of its four tabs, from GET /api/cf.
void cfIntegrationRows(std::vector<MenuRow> &rows, const Json &data);
} // namespace nativetv
