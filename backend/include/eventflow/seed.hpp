#pragma once
#include "eventflow/config.hpp"
#include "eventflow/database.hpp"

namespace eventflow {

void seedDemoData(Database& db, const Config& cfg);
void resetAdminCredentials(Database& db, const Config& cfg);

} // namespace eventflow
