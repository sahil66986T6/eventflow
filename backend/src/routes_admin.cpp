#include "eventflow/routes.hpp"
#include "eventflow/auth.hpp"
#include "json.hpp"
#include <algorithm>

namespace eventflow {

void registerAdminRoutes(httplib::Server& svr, Database& db) {
    // Analytics (calculated 100% from SQLite)
    svr.Get("/api/analytics", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER", "STAFF"});
        if (!user.has_value()) return;

        std::lock_guard<std::mutex> lock(db.mutex());

        int totalEvents = 0, publishedEvents = 0, ongoingEvents = 0, completedEvents = 0;
        {
            Statement s(db.handle(),
                "SELECT COUNT(*), "
                "SUM(CASE WHEN status='PUBLISHED' THEN 1 ELSE 0 END), "
                "SUM(CASE WHEN status='ONGOING' THEN 1 ELSE 0 END), "
                "SUM(CASE WHEN status='COMPLETED' THEN 1 ELSE 0 END) "
                "FROM events");
            if (s.step()) {
                totalEvents = s.colInt(0);
                publishedEvents = s.colInt(1);
                ongoingEvents = s.colInt(2);
                completedEvents = s.colInt(3);
            }
        }

        int totalRegistrations = 0, totalCheckins = 0, totalWaitlist = 0;
        double totalRevenue = 0.0;
        {
            Statement s(db.handle(),
                "SELECT COUNT(*), COALESCE(SUM(total_paid), 0) FROM registrations WHERE status = 'CONFIRMED'");
            if (s.step()) {
                totalRegistrations = s.colInt(0);
                totalRevenue = s.colDouble(1);
            }
        }
        {
            Statement s(db.handle(), "SELECT COUNT(*) FROM checkins");
            if (s.step()) totalCheckins = s.colInt(0);
        }
        {
            Statement s(db.handle(), "SELECT COUNT(*) FROM waitlist WHERE status = 'WAITING'");
            if (s.step()) totalWaitlist = s.colInt(0);
        }

        double checkinRate = totalRegistrations > 0
            ? std::round((static_cast<double>(totalCheckins) / totalRegistrations) * 1000.0) / 10.0
            : 0.0;

        // Revenue & registrations by category
        nlohmann::json byCategory = nlohmann::json::array();
        {
            Statement s(db.handle(),
                "SELECT e.category, COUNT(r.id) AS reg_count, COALESCE(SUM(r.total_paid), 0) AS rev "
                "FROM events e "
                "LEFT JOIN registrations r ON r.event_id = e.id AND r.status = 'CONFIRMED' "
                "GROUP BY e.category ORDER BY rev DESC");
            while (s.step()) {
                byCategory.push_back({
                    {"category", s.colText(0)},
                    {"registrations", s.colInt(1)},
                    {"revenue", s.colDouble(2)}
                });
            }
        }

        // Top events by registrations/revenue
        nlohmann::json topEvents = nlohmann::json::array();
        {
            Statement s(db.handle(),
                "SELECT e.id, e.title, e.category, e.status, e.max_capacity, "
                "COUNT(r.id) AS regs, COALESCE(SUM(r.total_paid), 0) AS rev, "
                "(SELECT COUNT(*) FROM checkins c WHERE c.event_id = e.id) AS checkins "
                "FROM events e "
                "LEFT JOIN registrations r ON r.event_id = e.id AND r.status = 'CONFIRMED' "
                "GROUP BY e.id ORDER BY rev DESC, regs DESC LIMIT 8");
            while (s.step()) {
                topEvents.push_back({
                    {"id", s.colInt64(0)},
                    {"title", s.colText(1)},
                    {"category", s.colText(2)},
                    {"status", s.colText(3)},
                    {"maxCapacity", s.colInt(4)},
                    {"registrations", s.colInt(5)},
                    {"revenue", s.colDouble(6)},
                    {"checkins", s.colInt(7)}
                });
            }
        }

        // Registrations by date (last 14 days / grouped by date)
        nlohmann::json regTimeline = nlohmann::json::array();
        {
            Statement s(db.handle(),
                "SELECT substr(registered_at, 1, 10) AS day, COUNT(*) AS cnt, COALESCE(SUM(total_paid), 0) AS rev "
                "FROM registrations WHERE status = 'CONFIRMED' "
                "GROUP BY day ORDER BY day ASC LIMIT 30");
            while (s.step()) {
                regTimeline.push_back({
                    {"date", s.colText(0)},
                    {"count", s.colInt(1)},
                    {"revenue", s.colDouble(2)}
                });
            }
        }

        // Venue utilization
        nlohmann::json venueStats = nlohmann::json::array();
        {
            Statement s(db.handle(),
                "SELECT v.id, v.name, v.capacity, COUNT(e.id) AS event_count "
                "FROM venues v LEFT JOIN events e ON e.venue_id = v.id AND e.status != 'CANCELLED' "
                "GROUP BY v.id ORDER BY event_count DESC");
            while (s.step()) {
                venueStats.push_back({
                    {"id", s.colInt64(0)},
                    {"name", s.colText(1)},
                    {"capacity", s.colInt(2)},
                    {"eventCount", s.colInt(3)}
                });
            }
        }

        sendJson(res, 200, {
            {"summary", {
                {"totalEvents", totalEvents},
                {"publishedEvents", publishedEvents},
                {"ongoingEvents", ongoingEvents},
                {"completedEvents", completedEvents},
                {"totalRegistrations", totalRegistrations},
                {"totalCheckins", totalCheckins},
                {"checkinRate", checkinRate},
                {"totalRevenue", totalRevenue},
                {"totalWaitlist", totalWaitlist}
            }},
            {"byCategory", byCategory},
            {"topEvents", topEvents},
            {"regTimeline", regTimeline},
            {"venueStats", venueStats}
        });
    });

    // Admin: list users
    svr.Get("/api/admin/users", [&db](const httplib::Request& req, httplib::Response& res) {
        auto admin = requireRole(db, req, res, {"ADMIN"});
        if (!admin.has_value()) return;

        nlohmann::json users = nlohmann::json::array();
        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(),
            "SELECT u.id, u.name, u.email, u.role, u.organization, u.is_active, u.created_at, "
            "(SELECT COUNT(*) FROM registrations r WHERE r.user_id = u.id AND r.status = 'CONFIRMED') AS reg_count "
            "FROM users u ORDER BY u.id ASC");
        while (s.step()) {
            users.push_back({
                {"id", s.colInt64(0)},
                {"name", s.colText(1)},
                {"email", s.colText(2)},
                {"role", s.colText(3)},
                {"organization", s.colText(4)},
                {"isActive", s.colInt(5) == 1},
                {"createdAt", s.colText(6)},
                {"registrationCount", s.colInt(7)}
            });
        }
        sendJson(res, 200, {{"users", users}});
    });

    // Admin: update user role or active status
    svr.Put(R"(/api/admin/users/(\d+))", [&db](const httplib::Request& req, httplib::Response& res) {
        auto admin = requireRole(db, req, res, {"ADMIN"});
        if (!admin.has_value()) return;
        long long targetId = std::stoll(req.matches[1]);

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        std::string role = body.value("role", "");
        bool isActive = body.value("isActive", true);

        if (role != "ADMIN" && role != "ORGANIZER" && role != "ATTENDEE" && role != "STAFF") {
            return sendError(res, 400, "Invalid role");
        }
        if (targetId == admin->id && !isActive) {
            return sendError(res, 400, "You cannot deactivate your own admin account");
        }

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(),
                "UPDATE users SET role = ?, is_active = ?, updated_at = datetime('now') WHERE id = ?");
            s.bindText(1, role);
            s.bindInt(2, isActive ? 1 : 0);
            s.bindInt64(3, targetId);
            s.step();

            if (!isActive) {
                Statement del(db.handle(), "DELETE FROM sessions WHERE user_id = ?");
                del.bindInt64(1, targetId);
                del.step();
            }
        }

        logAudit(db, admin->id, admin->email, "USER_UPDATED_BY_ADMIN", "user", targetId,
                 {{"role", role}, {"isActive", isActive}}, req.remote_addr);
        sendJson(res, 200, {{"message", "User updated"}});
    });

    // Admin: audit logs
    svr.Get("/api/admin/audit-logs", [&db](const httplib::Request& req, httplib::Response& res) {
        auto admin = requireRole(db, req, res, {"ADMIN"});
        if (!admin.has_value()) return;

        std::string actionFilter = req.has_param("action") ? req.get_param_value("action") : "";
        nlohmann::json logs = nlohmann::json::array();

        std::lock_guard<std::mutex> lock(db.mutex());
        std::string sql =
            "SELECT id, user_id, user_email, action, entity_type, entity_id, details_json, ip_address, created_at "
            "FROM audit_log ";
        if (!actionFilter.empty() && actionFilter != "ALL") {
            sql += "WHERE action LIKE ? ";
        }
        sql += "ORDER BY id DESC LIMIT 200";

        Statement s(db.handle(), sql);
        if (!actionFilter.empty() && actionFilter != "ALL") {
            s.bindText(1, "%" + actionFilter + "%");
        }

        while (s.step()) {
            nlohmann::json details = nlohmann::json::object();
            try { details = nlohmann::json::parse(s.colText(6)); } catch (...) {}
            logs.push_back({
                {"id", s.colInt64(0)},
                {"userId", s.isNull(1) ? nlohmann::json(nullptr) : nlohmann::json(s.colInt64(1))},
                {"userEmail", s.colText(2)},
                {"action", s.colText(3)},
                {"entityType", s.colText(4)},
                {"entityId", s.colInt64(5)},
                {"details", details},
                {"ipAddress", s.colText(7)},
                {"createdAt", s.colText(8)}
            });
        }
        sendJson(res, 200, {{"logs", logs}});
    });

    // Promo codes list & create (ADMIN / ORGANIZER)
    svr.Get("/api/promos", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;

        nlohmann::json promos = nlohmann::json::array();
        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(),
            "SELECT id, code, event_id, discount_percent, max_uses, current_uses, expires_at, is_active "
            "FROM promo_codes ORDER BY id DESC");
        while (s.step()) {
            promos.push_back({
                {"id", s.colInt64(0)},
                {"code", s.colText(1)},
                {"eventId", s.isNull(2) ? nlohmann::json(nullptr) : nlohmann::json(s.colInt64(2))},
                {"discountPercent", s.colInt(3)},
                {"maxUses", s.colInt(4)},
                {"currentUses", s.colInt(5)},
                {"expiresAt", s.colText(6)},
                {"isActive", s.colInt(7) == 1}
            });
        }
        sendJson(res, 200, {{"promos", promos}});
    });

    svr.Post("/api/promos", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        std::string code = sanitizeText(body.value("code", ""), 32);
        std::transform(code.begin(), code.end(), code.begin(), ::toupper);
        int pct = body.value("discountPercent", 10);
        int maxUses = body.value("maxUses", 100);
        std::string expiresAt = body.value("expiresAt", addHoursIso(24 * 30));

        if (code.size() < 3 || pct <= 0 || pct > 100 || maxUses <= 0) {
            return sendError(res, 400, "Invalid promo code parameters");
        }

        long long pid = 0;
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement chk(db.handle(), "SELECT id FROM promo_codes WHERE code = ? COLLATE NOCASE");
            chk.bindText(1, code);
            if (chk.step()) return sendError(res, 409, "Promo code already exists");

            Statement ins(db.handle(),
                "INSERT INTO promo_codes (code, discount_percent, max_uses, expires_at, is_active) VALUES (?, ?, ?, ?, 1)");
            ins.bindText(1, code);
            ins.bindInt(2, pct);
            ins.bindInt(3, maxUses);
            ins.bindText(4, expiresAt);
            ins.step();
            pid = db.lastInsertId();
        }

        logAudit(db, user->id, user->email, "PROMO_CREATED", "promo_code", pid, {{"code", code}}, req.remote_addr);
        sendJson(res, 201, {{"id", pid}, {"code", code}});
    });
}

} // namespace eventflow
