#include "eventflow/routes.hpp"
#include "eventflow/auth.hpp"
#include "json.hpp"
#include <algorithm>

namespace eventflow {

void registerAuthRoutes(httplib::Server& svr, Database& db, const Config& cfg) {
    svr.Get("/api/health", [&cfg](const httplib::Request&, httplib::Response& res) {
        sendJson(res, 200, {
            {"status", "ok"},
            {"service", "eventflow-cpp"},
            {"demoMode", cfg.demo_mode},
            {"aiEnabled", !cfg.gemini_api_key.empty()}
        });
    });

    svr.Post("/api/auth/register", [&db, &cfg](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            return sendError(res, 400, "Invalid JSON payload");
        }

        std::string name = sanitizeText(body.value("name", ""), 120);
        std::string email = sanitizeText(body.value("email", ""), 160);
        std::transform(email.begin(), email.end(), email.begin(), ::tolower);
        std::string password = body.value("password", "");
        std::string requestedRole = body.value("role", "ATTENDEE");
        std::string org = sanitizeText(body.value("organization", ""), 120);

        if (name.size() < 2) return sendError(res, 400, "Name must be at least 2 characters");
        if (!isValidEmail(email)) return sendError(res, 400, "Valid email address is required");
        if (password.size() < 8) return sendError(res, 400, "Password must be at least 8 characters");

        // Public registration only permits ATTENDEE or ORGANIZER
        std::string role = (requestedRole == "ORGANIZER") ? "ORGANIZER" : "ATTENDEE";
        std::string pwHash = hashPassword(password);

        long long newUserId = 0;
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement check(db.handle(), "SELECT id FROM users WHERE email = ?");
            check.bindText(1, email);
            if (check.step()) {
                return sendError(res, 409, "An account with this email already exists");
            }

            Statement ins(db.handle(),
                "INSERT INTO users (name, email, password_hash, role, organization) VALUES (?, ?, ?, ?, ?)");
            ins.bindText(1, name);
            ins.bindText(2, email);
            ins.bindText(3, pwHash);
            ins.bindText(4, role);
            ins.bindText(5, org);
            ins.step();
            newUserId = db.lastInsertId();
        }

        std::string rawToken = generateSecureToken(32);
        std::string tokenHash = sha256Hex(rawToken);
        std::string expiresAt = addHoursIso(cfg.session_ttl_hours);

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(),
                "INSERT INTO sessions (user_id, token_hash, expires_at, ip_address, user_agent) VALUES (?, ?, ?, ?, ?)");
            s.bindInt64(1, newUserId);
            s.bindText(2, tokenHash);
            s.bindText(3, expiresAt);
            s.bindText(4, req.remote_addr);
            s.bindText(5, req.has_header("User-Agent") ? req.get_header_value("User-Agent") : "");
            s.step();
        }

        createNotification(db, newUserId, "Welcome to EventFlow!",
                           "Your account is active. Explore upcoming events or manage your profile.",
                           "SUCCESS", "/events");
        logAudit(db, newUserId, email, "USER_REGISTERED", "user", newUserId,
                 {{"role", role}}, req.remote_addr);

        sendJson(res, 201, {
            {"token", rawToken},
            {"expiresAt", expiresAt},
            {"user", {
                {"id", newUserId},
                {"name", name},
                {"email", email},
                {"role", role},
                {"organization", org}
            }}
        });
    });

    svr.Post("/api/auth/login", [&db, &cfg](const httplib::Request& req, httplib::Response& res) {
        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            return sendError(res, 400, "Invalid JSON payload");
        }

        std::string email = sanitizeText(body.value("email", ""), 160);
        std::transform(email.begin(), email.end(), email.begin(), ::tolower);
        std::string password = body.value("password", "");
        std::string rateKey = req.remote_addr + ":" + email;

        if (!checkLoginRateLimit(rateKey)) {
            return sendError(res, 429, "Too many failed login attempts. Please try again in 5 minutes.");
        }

        if (email.empty() || password.empty()) {
            return sendError(res, 400, "Email and password are required");
        }

        long long userId = 0;
        std::string name, storedHash, role, org, bio, phone;
        int isActive = 0;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(),
                "SELECT id, name, password_hash, role, organization, bio, phone, is_active "
                "FROM users WHERE email = ?");
            s.bindText(1, email);
            if (!s.step()) {
                recordFailedLogin(rateKey);
                return sendError(res, 401, "Invalid email or password");
            }
            userId = s.colInt64(0);
            name = s.colText(1);
            storedHash = s.colText(2);
            role = s.colText(3);
            org = s.colText(4);
            bio = s.colText(5);
            phone = s.colText(6);
            isActive = s.colInt(7);
        }

        if (isActive != 1) {
            return sendError(res, 403, "Account is deactivated. Contact an administrator.");
        }

        if (!verifyPassword(password, storedHash)) {
            recordFailedLogin(rateKey);
            return sendError(res, 401, "Invalid email or password");
        }

        clearLoginRateLimit(rateKey);

        std::string rawToken = generateSecureToken(32);
        std::string tokenHash = sha256Hex(rawToken);
        std::string expiresAt = addHoursIso(cfg.session_ttl_hours);

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(),
                "INSERT INTO sessions (user_id, token_hash, expires_at, ip_address, user_agent) VALUES (?, ?, ?, ?, ?)");
            s.bindInt64(1, userId);
            s.bindText(2, tokenHash);
            s.bindText(3, expiresAt);
            s.bindText(4, req.remote_addr);
            s.bindText(5, req.has_header("User-Agent") ? req.get_header_value("User-Agent") : "");
            s.step();
        }

        logAudit(db, userId, email, "USER_LOGIN", "session", userId, {{"role", role}}, req.remote_addr);

        sendJson(res, 200, {
            {"token", rawToken},
            {"expiresAt", expiresAt},
            {"user", {
                {"id", userId},
                {"name", name},
                {"email", email},
                {"role", role},
                {"organization", org},
                {"bio", bio},
                {"phone", phone}
            }}
        });
    });

    svr.Post("/api/auth/logout", [&db](const httplib::Request& req, httplib::Response& res) {
        std::string token = extractBearerToken(req);
        auto user = authenticateRequest(db, req);
        if (!token.empty()) {
            std::string tokenHash = sha256Hex(token);
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(), "DELETE FROM sessions WHERE token_hash = ?");
            s.bindText(1, tokenHash);
            s.step();
        }
        if (user.has_value()) {
            logAudit(db, user->id, user->email, "USER_LOGOUT", "session", user->id, {}, req.remote_addr);
        }
        sendJson(res, 200, {{"message", "Logged out successfully"}});
    });

    svr.Get("/api/auth/me", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;

        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(),
            "SELECT id, name, email, role, organization, bio, phone, created_at FROM users WHERE id = ?");
        s.bindInt64(1, user->id);
        if (!s.step()) return sendError(res, 404, "User not found");

        sendJson(res, 200, {
            {"id", s.colInt64(0)},
            {"name", s.colText(1)},
            {"email", s.colText(2)},
            {"role", s.colText(3)},
            {"organization", s.colText(4)},
            {"bio", s.colText(5)},
            {"phone", s.colText(6)},
            {"createdAt", s.colText(7)}
        });
    });

    svr.Put("/api/auth/profile", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;

        nlohmann::json body;
        try {
            body = nlohmann::json::parse(req.body);
        } catch (...) {
            return sendError(res, 400, "Invalid JSON payload");
        }

        std::string name = sanitizeText(body.value("name", user->name), 120);
        std::string org = sanitizeText(body.value("organization", ""), 120);
        std::string bio = sanitizeText(body.value("bio", ""), 500);
        std::string phone = sanitizeText(body.value("phone", ""), 40);

        if (name.size() < 2) return sendError(res, 400, "Name must be at least 2 characters");

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(),
                "UPDATE users SET name = ?, organization = ?, bio = ?, phone = ?, updated_at = datetime('now') WHERE id = ?");
            s.bindText(1, name);
            s.bindText(2, org);
            s.bindText(3, bio);
            s.bindText(4, phone);
            s.bindInt64(5, user->id);
            s.step();
        }

        if (body.contains("newPassword") && body["newPassword"].is_string() && !body["newPassword"].get<std::string>().empty()) {
            std::string curPw = body.value("currentPassword", "");
            std::string newPw = body.value("newPassword", "");
            if (newPw.size() < 8) return sendError(res, 400, "New password must be at least 8 characters");

            std::string storedHash;
            {
                std::lock_guard<std::mutex> lock(db.mutex());
                Statement q(db.handle(), "SELECT password_hash FROM users WHERE id = ?");
                q.bindInt64(1, user->id);
                if (q.step()) storedHash = q.colText(0);
            }
            if (!verifyPassword(curPw, storedHash)) {
                return sendError(res, 400, "Current password is incorrect");
            }
            std::string nextHash = hashPassword(newPw);
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement u(db.handle(), "UPDATE users SET password_hash = ? WHERE id = ?");
            u.bindText(1, nextHash);
            u.bindInt64(2, user->id);
            u.step();
        }

        logAudit(db, user->id, user->email, "PROFILE_UPDATED", "user", user->id, {}, req.remote_addr);
        sendJson(res, 200, {{"message", "Profile updated"}});
    });

    svr.Get("/api/notifications", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;

        nlohmann::json list = nlohmann::json::array();
        int unread = 0;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(),
                "SELECT id, title, message, type, is_read, link, created_at "
                "FROM notifications WHERE user_id = ? ORDER BY created_at DESC, id DESC LIMIT 50");
            s.bindInt64(1, user->id);
            while (s.step()) {
                bool isRead = s.colInt(4) == 1;
                if (!isRead) unread++;
                list.push_back({
                    {"id", s.colInt64(0)},
                    {"title", s.colText(1)},
                    {"message", s.colText(2)},
                    {"type", s.colText(3)},
                    {"isRead", isRead},
                    {"link", s.colText(5)},
                    {"createdAt", s.colText(6)}
                });
            }
        }

        sendJson(res, 200, {{"notifications", list}, {"unreadCount", unread}});
    });

    svr.Post(R"(/api/notifications/(\d+)/read)", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;
        long long nid = std::stoll(req.matches[1]);

        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(), "UPDATE notifications SET is_read = 1 WHERE id = ? AND user_id = ?");
        s.bindInt64(1, nid);
        s.bindInt64(2, user->id);
        s.step();
        sendJson(res, 200, {{"message", "Marked as read"}});
    });

    svr.Post("/api/notifications/read-all", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;

        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(), "UPDATE notifications SET is_read = 1 WHERE user_id = ?");
        s.bindInt64(1, user->id);
        s.step();
        sendJson(res, 200, {{"message", "All notifications marked as read"}});
    });
}

} // namespace eventflow
