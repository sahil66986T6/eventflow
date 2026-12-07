#pragma once
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace eventflow {

struct Config {
    int port = 8080;
    std::string host = "0.0.0.0";
    std::string public_dir = "./public";
    std::string db_path = "./data/eventflow.db";
    std::string jwt_secret = "eventflow-dev-secret-change-in-production";
    int session_ttl_hours = 24;
    bool demo_mode = true;
    std::string admin_email = "";
    std::string admin_password = "";
    std::string gemini_api_key = "";
    std::string gemini_model = "gemini-3.5-flash";
};

inline std::string trimStr(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n\"'");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n\"'");
    return s.substr(start, end - start + 1);
}

inline void loadDotEnv(const std::string& path = ".env") {
    std::ifstream file(path);
    if (!file.is_open()) return;
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;
        std::string key = trimStr(line.substr(0, pos));
        std::string val = trimStr(line.substr(pos + 1));
        if (!key.empty() && std::getenv(key.c_str()) == nullptr) {
#ifdef _WIN32
            _putenv_s(key.c_str(), val.c_str());
#else
            setenv(key.c_str(), val.c_str(), 0);
#endif
        }
    }
}

inline std::string getEnvStr(const char* name, const std::string& def) {
    const char* val = std::getenv(name);
    if (!val) return def;
    std::string trimmed = trimStr(std::string(val));
    return !trimmed.empty() ? trimmed : def;
}

inline Config loadConfig() {
    loadDotEnv(".env");
    Config cfg;
    try {
        cfg.port = std::stoi(getEnvStr("PORT", "8080"));
    } catch (...) {
        cfg.port = 8080;
    }
    cfg.host = getEnvStr("HOST", "0.0.0.0");
    cfg.public_dir = getEnvStr("PUBLIC_DIR", "./public");
    cfg.db_path = getEnvStr("DB_PATH", "./data/eventflow.db");
    cfg.jwt_secret = getEnvStr("JWT_SECRET", cfg.jwt_secret);
    try {
        cfg.session_ttl_hours = std::stoi(getEnvStr("SESSION_TTL_HOURS", "24"));
    } catch (...) {
        cfg.session_ttl_hours = 24;
    }
    std::string dm = getEnvStr("DEMO_MODE", "true");
    cfg.demo_mode = (dm == "true" || dm == "1" || dm == "TRUE");
    cfg.admin_email = getEnvStr("ADMIN_EMAIL", "");
    cfg.admin_password = getEnvStr("ADMIN_PASSWORD", "");
    cfg.gemini_api_key = trimStr(getEnvStr("GEMINI_API_KEY", ""));
    cfg.gemini_model = trimStr(getEnvStr("GEMINI_MODEL", "gemini-3.5-flash"));
    return cfg;
}

} // namespace eventflow
