#include "eventflow/auth.hpp"
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <mutex>
#include <regex>
#include <sstream>
#include <unordered_map>

namespace eventflow {

namespace {

std::string toHex(const unsigned char* data, size_t len) {
    std::ostringstream oss;
    for (size_t i = 0; i < len; ++i) {
        oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(data[i]);
    }
    return oss.str();
}

std::vector<unsigned char> fromHex(const std::string& hex) {
    std::vector<unsigned char> out;
    if (hex.size() % 2 != 0) return out;
    out.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        unsigned int byte = 0;
        std::istringstream iss(hex.substr(i, 2));
        iss >> std::hex >> byte;
        out.push_back(static_cast<unsigned char>(byte));
    }
    return out;
}

struct RateBucket {
    int attempts = 0;
    std::chrono::steady_clock::time_point windowStart;
};

std::mutex g_rateMutex;
std::unordered_map<std::string, RateBucket> g_rateBuckets;

} // namespace

std::string sha256Hex(const std::string& input) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char*>(input.data()), input.size(), hash);
    return toHex(hash, SHA256_DIGEST_LENGTH);
}

std::string generateSecureToken(size_t numBytes) {
    std::vector<unsigned char> buf(numBytes);
    if (RAND_bytes(buf.data(), static_cast<int>(numBytes)) != 1) {
        throw std::runtime_error("RAND_bytes failed");
    }
    return toHex(buf.data(), buf.size());
}

std::string hashPassword(const std::string& password) {
    const int iterations = 100000;
    unsigned char salt[16];
    if (RAND_bytes(salt, sizeof(salt)) != 1) {
        throw std::runtime_error("RAND_bytes failed");
    }
    unsigned char dk[32];
    if (PKCS5_PBKDF2_HMAC(password.c_str(), static_cast<int>(password.size()),
                          salt, sizeof(salt), iterations, EVP_sha256(),
                          sizeof(dk), dk) != 1) {
        throw std::runtime_error("PBKDF2 failed");
    }
    return "pbkdf2_sha256$" + std::to_string(iterations) + "$" +
           toHex(salt, sizeof(salt)) + "$" + toHex(dk, sizeof(dk));
}

bool verifyPassword(const std::string& password, const std::string& storedHash) {
    std::istringstream iss(storedHash);
    std::string algo, iterStr, saltHex, hashHex;
    if (!std::getline(iss, algo, '$') ||
        !std::getline(iss, iterStr, '$') ||
        !std::getline(iss, saltHex, '$') ||
        !std::getline(iss, hashHex, '$')) {
        return false;
    }
    if (algo != "pbkdf2_sha256") return false;
    int iterations = 0;
    try {
        iterations = std::stoi(iterStr);
    } catch (...) {
        return false;
    }
    auto salt = fromHex(saltHex);
    auto expected = fromHex(hashHex);
    if (salt.empty() || expected.empty()) return false;

    std::vector<unsigned char> dk(expected.size());
    if (PKCS5_PBKDF2_HMAC(password.c_str(), static_cast<int>(password.size()),
                          salt.data(), static_cast<int>(salt.size()),
                          iterations, EVP_sha256(),
                          static_cast<int>(dk.size()), dk.data()) != 1) {
        return false;
    }
    return CRYPTO_memcmp(dk.data(), expected.data(), dk.size()) == 0;
}

std::string sanitizeText(const std::string& input, size_t maxLen) {
    std::string out;
    out.reserve(std::min(input.size(), maxLen));
    for (size_t i = 0; i < input.size() && out.size() < maxLen; ++i) {
        char c = input[i];
        if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else if (c == '\0') continue;
        else out += c;
    }
    // Trim leading/trailing spaces
    size_t start = out.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = out.find_last_not_of(" \t\r\n");
    return out.substr(start, end - start + 1);
}

bool isValidEmail(const std::string& email) {
    if (email.size() < 5 || email.size() > 160) return false;
    static const std::regex re(R"(^[A-Za-z0-9._%+\-]+@[A-Za-z0-9.\-]+\.[A-Za-z]{2,}$)");
    return std::regex_match(email, re);
}

static std::string formatUtcTime(std::time_t t) {
    std::tm tmUtc{};
#ifdef _WIN32
    gmtime_s(&tmUtc, &t);
#else
    gmtime_r(&t, &tmUtc);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmUtc);
    return std::string(buf);
}

std::string currentIsoTimestamp() {
    return formatUtcTime(std::time(nullptr));
}

std::string addHoursIso(int hours) {
    return formatUtcTime(std::time(nullptr) + static_cast<std::time_t>(hours) * 3600);
}

bool checkLoginRateLimit(const std::string& key) {
    std::lock_guard<std::mutex> lock(g_rateMutex);
    auto now = std::chrono::steady_clock::now();
    auto it = g_rateBuckets.find(key);
    if (it == g_rateBuckets.end()) return true;
    auto elapsed = std::chrono::duration_cast<std::chrono::minutes>(now - it->second.windowStart).count();
    if (elapsed >= 5) {
        g_rateBuckets.erase(it);
        return true;
    }
    return it->second.attempts < 10;
}

void recordFailedLogin(const std::string& key) {
    std::lock_guard<std::mutex> lock(g_rateMutex);
    auto now = std::chrono::steady_clock::now();
    auto& b = g_rateBuckets[key];
    if (b.attempts == 0 ||
        std::chrono::duration_cast<std::chrono::minutes>(now - b.windowStart).count() >= 5) {
        b.attempts = 1;
        b.windowStart = now;
    } else {
        b.attempts++;
    }
}

void clearLoginRateLimit(const std::string& key) {
    std::lock_guard<std::mutex> lock(g_rateMutex);
    g_rateBuckets.erase(key);
}

std::string extractBearerToken(const httplib::Request& req) {
    if (req.has_header("Authorization")) {
        std::string auth = req.get_header_value("Authorization");
        const std::string prefix = "Bearer ";
        if (auth.rfind(prefix, 0) == 0) {
            return auth.substr(prefix.size());
        }
    }
    return "";
}

std::optional<UserContext> authenticateRequest(Database& db, const httplib::Request& req) {
    std::string token = extractBearerToken(req);
    if (token.empty()) return std::nullopt;
    std::string tokenHash = sha256Hex(token);
    std::string now = currentIsoTimestamp();

    std::lock_guard<std::mutex> lock(db.mutex());
    Statement stmt(db.handle(),
        "SELECT u.id, u.name, u.email, u.role, u.is_active "
        "FROM sessions s "
        "JOIN users u ON s.user_id = u.id "
        "WHERE s.token_hash = ? AND s.expires_at > ? AND u.is_active = 1");
    stmt.bindText(1, tokenHash);
    stmt.bindText(2, now);
    if (!stmt.step()) return std::nullopt;

    UserContext ctx;
    ctx.id = stmt.colInt64(0);
    ctx.name = stmt.colText(1);
    ctx.email = stmt.colText(2);
    ctx.role = stmt.colText(3);
    ctx.is_active = stmt.colInt(4) == 1;
    return ctx;
}

void sendJson(httplib::Response& res, int status, const nlohmann::json& body) {
    res.status = status;
    res.set_header("X-Content-Type-Options", "nosniff");
    res.set_header("X-Frame-Options", "DENY");
    res.set_content(body.dump(), "application/json");
}

void sendError(httplib::Response& res, int status, const std::string& message) {
    sendJson(res, status, nlohmann::json{{"error", message}});
}

std::optional<UserContext> requireAuth(Database& db, const httplib::Request& req, httplib::Response& res) {
    auto user = authenticateRequest(db, req);
    if (!user.has_value()) {
        sendError(res, 401, "Authentication required");
        return std::nullopt;
    }
    return user;
}

std::optional<UserContext> requireRole(Database& db, const httplib::Request& req, httplib::Response& res,
                                       const std::vector<std::string>& allowedRoles) {
    auto user = requireAuth(db, req, res);
    if (!user.has_value()) return std::nullopt;
    if (std::find(allowedRoles.begin(), allowedRoles.end(), user->role) == allowedRoles.end()) {
        sendError(res, 403, "Insufficient permissions for this action");
        return std::nullopt;
    }
    return user;
}

void logAudit(Database& db, std::optional<long long> userId, const std::string& userEmail,
              const std::string& action, const std::string& entityType,
              long long entityId, const nlohmann::json& details, const std::string& ip) {
    std::lock_guard<std::mutex> lock(db.mutex());
    Statement stmt(db.handle(),
        "INSERT INTO audit_log (user_id, user_email, action, entity_type, entity_id, details_json, ip_address) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)");
    if (userId.has_value()) stmt.bindInt64(1, *userId);
    else stmt.bindNull(1);
    stmt.bindText(2, userEmail);
    stmt.bindText(3, action);
    stmt.bindText(4, entityType);
    stmt.bindInt64(5, entityId);
    stmt.bindText(6, details.dump());
    stmt.bindText(7, ip);
    stmt.step();
}

void createNotification(Database& db, long long userId, const std::string& title,
                        const std::string& message, const std::string& type,
                        const std::string& link) {
    std::lock_guard<std::mutex> lock(db.mutex());
    Statement stmt(db.handle(),
        "INSERT INTO notifications (user_id, title, message, type, link) VALUES (?, ?, ?, ?, ?)");
    stmt.bindInt64(1, userId);
    stmt.bindText(2, title);
    stmt.bindText(3, message);
    stmt.bindText(4, type);
    stmt.bindText(5, link);
    stmt.step();
}

} // namespace eventflow
