#pragma once
#include "eventflow/config.hpp"
#include "eventflow/database.hpp"
#include "httplib.h"

namespace eventflow {

void registerAuthRoutes(httplib::Server& svr, Database& db, const Config& cfg);
void registerEventRoutes(httplib::Server& svr, Database& db);
void registerRegistrationRoutes(httplib::Server& svr, Database& db);
void registerAdminRoutes(httplib::Server& svr, Database& db);
void registerAIRoutes(httplib::Server& svr, Database& db, const Config& cfg);

} // namespace eventflow
