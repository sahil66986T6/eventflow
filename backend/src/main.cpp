#include "eventflow/config.hpp"
#include "eventflow/database.hpp"
#include "eventflow/routes.hpp"
#include "eventflow/seed.hpp"
#include "httplib.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;

int main(int argc, char* argv[]) {
    try {
        bool resetAdminFlag = false;
        for (int i = 1; i < argc; ++i) {
            if (std::string(argv[i]) == "--reset-admin") {
                resetAdminFlag = true;
            }
        }
        std::string resetEnv = eventflow::getEnvStr("RESET_ADMIN", "false");
        bool resetAdminEnv = (resetEnv == "true" || resetEnv == "1" || resetEnv == "TRUE");

        eventflow::Config cfg = eventflow::loadConfig();
        std::cout << "[EventFlow] Starting C++17 server...\n";
        std::cout << "[EventFlow] DB_PATH=" << cfg.db_path
                  << " DEMO_MODE=" << (cfg.demo_mode ? "true" : "false")
                  << " PUBLIC_DIR=" << cfg.public_dir << "\n";

        eventflow::Database db(cfg.db_path);
        db.initSchema();
        eventflow::seedDemoData(db, cfg);

        if (resetAdminFlag || resetAdminEnv) {
            eventflow::resetAdminCredentials(db, cfg);
            std::string targetEmail = !cfg.admin_email.empty() ? cfg.admin_email : "admin@eventflow.demo";
            std::cout << "[EventFlow] Admin credentials updated for " << targetEmail << "\n";
            if (resetAdminFlag) {
                return 0;
            }
        }
        std::cout << "[EventFlow] Database initialized successfully.\n";

        httplib::Server svr;
        svr.set_payload_max_length(1024 * 1024 * 4); // 4MB

        // Register REST API routes
        eventflow::registerAuthRoutes(svr, db, cfg);
        eventflow::registerEventRoutes(svr, db);
        eventflow::registerRegistrationRoutes(svr, db);
        eventflow::registerAdminRoutes(svr, db);
        eventflow::registerAIRoutes(svr, db, cfg);

        // Serve static frontend assets if PUBLIC_DIR exists
        if (fs::exists(cfg.public_dir)) {
            svr.set_mount_point("/", cfg.public_dir);
        }

        // SPA client-side routing fallback for non-API routes
        svr.set_error_handler([&cfg](const httplib::Request& req, httplib::Response& res) {
            if (req.path.rfind("/api/", 0) == 0) {
                if (res.body.empty()) {
                    res.set_content(R"({"error":"API endpoint not found"})", "application/json");
                }
                return;
            }
            if (res.status == 404) {
                fs::path indexPath = fs::path(cfg.public_dir) / "index.html";
                if (fs::exists(indexPath)) {
                    std::ifstream ifs(indexPath, std::ios::binary);
                    std::ostringstream oss;
                    oss << ifs.rdbuf();
                    res.status = 200;
                    res.set_content(oss.str(), "text/html; charset=utf-8");
                    return;
                }
            }
        });

        std::cout << "[EventFlow] Listening on http://" << cfg.host << ":" << cfg.port << "\n";
        if (!svr.listen(cfg.host, cfg.port)) {
            std::cerr << "[EventFlow] Failed to bind to " << cfg.host << ":" << cfg.port << "\n";
            return 1;
        }
    } catch (const std::exception& ex) {
        std::cerr << "[EventFlow] Fatal error: " << ex.what() << "\n";
        return 1;
    }
    return 0;
}
