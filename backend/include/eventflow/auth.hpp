#pragma once
#include "eventflow/config.hpp"
#include "eventflow/database.hpp"
#include "httplib.h"
#include "json.hpp"
#include <optional>
#include <string>
#include <vector>

namespace eventflow {

struct UserContext {
    long long id = 0;
    std::string name;
    std::string email;
    std::string role; // ADMIN, ORGANIZER, ATTENDEE, STAFF
    bool is_active = true;
};

// Password & token security
std::string hashPassword(const std::string& password);
bool verifyPassword(const std::string& password, const std::string& storedHash);
std::string generateSecureToken(size_t numBytes = 32);
std::string sha256Hex(const std::string& input);

// Input & XSS sanitization
std::string sanitizeText(const std::string& input, size_t maxLen = 4000);
bool isValidEmail(const std::string& email);
std::string currentIsoTimestamp();
std::string addHoursIso(int hours);

// Rate limiting
bool checkLoginRateLimit(const std::string& key);
void recordFailedLogin(const std::string& key);
void clearLoginRateLimit(const std::string& key);

// Auth middleware helpers
std::string extractBearerToken(const httplib::Request& req);
std::optional<UserContext> authenticateRequest(Database& db, const httplib::Request& req);
std::optional<UserContext> requireAuth(Database& db, const httplib::Request& req, httplib::Response& res);
std::optional<UserContext> requireRole(Database& db, const httplib::Request& req, httplib::Response& res,
                                       const std::vector<std::string>& allowedRoles);

// JSON response helpers
void sendJson(httplib::Response& res, int status, const nlohmann::json& body);
void sendError(httplib::Response& res, int status, const std::string& message);

// Audit & notifications (caller must NOT hold db.mutex() when calling these)
void logAudit(Database& db, std::optional<long long> userId, const std::string& userEmail,
              const std::string& action, const std::string& entityType,
              long long entityId, const nlohmann::json& details, const std::string& ip);

void createNotification(Database& db, long long userId, const std::string& title,
                        const std::string& message, const std::string& type,
                        const std::string& link = "");

} // namespace eventflow
