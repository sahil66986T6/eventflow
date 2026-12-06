#include "eventflow/routes.hpp"
#include "eventflow/auth.hpp"
#include "json.hpp"
#include <algorithm>
#include <cmath>
#include <optional>

namespace eventflow {

void registerRegistrationRoutes(httplib::Server& svr, Database& db) {
    // Validate promo code
    svr.Post("/api/promo/validate", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        std::string code = sanitizeText(body.value("code", ""), 40);
        long long eventId = body.value("eventId", 0LL);
        if (code.empty()) return sendError(res, 400, "Promo code is required");

        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(),
            "SELECT id, code, event_id, discount_percent, max_uses, current_uses, expires_at, is_active "
            "FROM promo_codes WHERE code = ? COLLATE NOCASE");
        s.bindText(1, code);
        if (!s.step()) return sendError(res, 404, "Promo code not found");

        bool isActive = s.colInt(7) == 1;
        int maxUses = s.colInt(4);
        int curUses = s.colInt(5);
        std::string exp = s.colText(6);
        std::string now = currentIsoTimestamp();

        if (!isActive || curUses >= maxUses || exp < now) {
            return sendError(res, 400, "Promo code is expired or no longer active");
        }
        if (!s.isNull(2) && eventId > 0 && s.colInt64(2) != eventId) {
            return sendError(res, 400, "Promo code is not valid for this event");
        }

        sendJson(res, 200, {
            {"valid", true},
            {"promoId", s.colInt64(0)},
            {"code", s.colText(1)},
            {"discountPercent", s.colInt(3)}
        });
    });

    // Register for an event
    svr.Post(R"(/api/events/(\d+)/register)", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;
        long long eventId = std::stoll(req.matches[1]);

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        long long tierId = body.value("tierId", 0LL);
        std::string promoCode = sanitizeText(body.value("promoCode", ""), 40);
        if (tierId <= 0) return sendError(res, 400, "Ticket tier is required");

        long long regId = 0;
        std::string qrCode;
        std::string eventTitle;
        double totalPaid = 0.0;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            db.exec("BEGIN TRANSACTION;");
            try {
                Statement ev(db.handle(),
                    "SELECT title, status, max_capacity, "
                    "COALESCE((SELECT SUM(quantity_sold) FROM ticket_tiers WHERE event_id = events.id), 0) "
                    "FROM events WHERE id = ?");
                ev.bindInt64(1, eventId);
                if (!ev.step()) {
                    db.exec("ROLLBACK;");
                    return sendError(res, 404, "Event not found");
                }
                eventTitle = ev.colText(0);
                std::string status = ev.colText(1);
                int maxCap = ev.colInt(2);
                int totalSold = ev.colInt(3);

                if (status != "PUBLISHED" && status != "ONGOING") {
                    db.exec("ROLLBACK;");
                    return sendError(res, 400, "Registration is only open for published or ongoing events");
                }

                // Check duplicate registration
                Statement dup(db.handle(),
                    "SELECT id FROM registrations WHERE event_id = ? AND user_id = ? AND status = 'CONFIRMED'");
                dup.bindInt64(1, eventId);
                dup.bindInt64(2, user->id);
                if (dup.step()) {
                    db.exec("ROLLBACK;");
                    return sendError(res, 409, "You are already registered for this event");
                }

                if (totalSold >= maxCap) {
                    db.exec("ROLLBACK;");
                    return sendError(res, 409, "Event has reached full capacity. You can join the waitlist.");
                }

                Statement ts(db.handle(),
                    "SELECT price, quantity_total, quantity_sold FROM ticket_tiers WHERE id = ? AND event_id = ?");
                ts.bindInt64(1, tierId);
                ts.bindInt64(2, eventId);
                if (!ts.step()) {
                    db.exec("ROLLBACK;");
                    return sendError(res, 404, "Ticket tier not found for this event");
                }
                double unitPrice = ts.colDouble(0);
                int tierTotal = ts.colInt(1);
                int tierSold = ts.colInt(2);
                if (tierSold >= tierTotal) {
                    db.exec("ROLLBACK;");
                    return sendError(res, 409, "Selected ticket tier is sold out");
                }

                std::optional<long long> promoId;
                double discountAmt = 0.0;
                if (!promoCode.empty()) {
                    Statement ps(db.handle(),
                        "SELECT id, event_id, discount_percent, max_uses, current_uses, expires_at, is_active "
                        "FROM promo_codes WHERE code = ? COLLATE NOCASE");
                    ps.bindText(1, promoCode);
                    if (!ps.step()) {
                        db.exec("ROLLBACK;");
                        return sendError(res, 400, "Invalid promo code");
                    }
                    if (ps.colInt(6) != 1 || ps.colInt(4) >= ps.colInt(3) || ps.colText(5) < currentIsoTimestamp() ||
                        (!ps.isNull(1) && ps.colInt64(1) != eventId)) {
                        db.exec("ROLLBACK;");
                        return sendError(res, 400, "Promo code is expired or not applicable");
                    }
                    promoId = ps.colInt64(0);
                    int pct = ps.colInt(2);
                    discountAmt = std::round(unitPrice * (pct / 100.0) * 100.0) / 100.0;

                    Statement pu(db.handle(), "UPDATE promo_codes SET current_uses = current_uses + 1 WHERE id = ?");
                    pu.bindInt64(1, *promoId);
                    pu.step();
                }

                totalPaid = std::max(0.0, unitPrice - discountAmt);
                qrCode = "EF-" + std::to_string(eventId) + "-" + generateSecureToken(6);

                Statement ins(db.handle(),
                    "INSERT INTO registrations (event_id, user_id, tier_id, promo_code_id, status, quantity, unit_price, discount_amount, total_paid, qr_code) "
                    "VALUES (?, ?, ?, ?, 'CONFIRMED', 1, ?, ?, ?, ?)");
                ins.bindInt64(1, eventId);
                ins.bindInt64(2, user->id);
                ins.bindInt64(3, tierId);
                if (promoId.has_value()) ins.bindInt64(4, *promoId);
                else ins.bindNull(4);
                ins.bindDouble(5, unitPrice);
                ins.bindDouble(6, discountAmt);
                ins.bindDouble(7, totalPaid);
                ins.bindText(8, qrCode);
                ins.step();
                regId = db.lastInsertId();

                Statement tu(db.handle(), "UPDATE ticket_tiers SET quantity_sold = quantity_sold + 1 WHERE id = ?");
                tu.bindInt64(1, tierId);
                tu.step();

                db.exec("COMMIT;");
            } catch (...) {
                db.exec("ROLLBACK;");
                throw;
            }
        }

        createNotification(db, user->id, "Registration Confirmed",
                           "Your ticket for '" + eventTitle + "' is ready. QR: " + qrCode,
                           "SUCCESS", "/tickets");
        logAudit(db, user->id, user->email, "REGISTRATION_CREATED", "registration", regId,
                 {{"eventId", eventId}, {"totalPaid", totalPaid}}, req.remote_addr);

        sendJson(res, 201, {
            {"id", regId},
            {"qrCode", qrCode},
            {"totalPaid", totalPaid},
            {"message", "Registration confirmed"}
        });
    });

    // Join waitlist
    svr.Post(R"(/api/events/(\d+)/waitlist)", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;
        long long eventId = std::stoll(req.matches[1]);

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            body = nlohmann::json::object();
        }
        long long tierId = body.value("tierId", 0LL);

        int pos = 1;
        long long wid = 0;
        std::string evTitle;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement ev(db.handle(), "SELECT title FROM events WHERE id = ?");
            ev.bindInt64(1, eventId);
            if (!ev.step()) return sendError(res, 404, "Event not found");
            evTitle = ev.colText(0);

            Statement dupReg(db.handle(),
                "SELECT id FROM registrations WHERE event_id = ? AND user_id = ? AND status = 'CONFIRMED'");
            dupReg.bindInt64(1, eventId);
            dupReg.bindInt64(2, user->id);
            if (dupReg.step()) return sendError(res, 409, "You are already registered for this event");

            Statement dupWl(db.handle(),
                "SELECT id FROM waitlist WHERE event_id = ? AND user_id = ? AND status = 'WAITING'");
            dupWl.bindInt64(1, eventId);
            dupWl.bindInt64(2, user->id);
            if (dupWl.step()) return sendError(res, 409, "You are already on the waitlist for this event");

            if (tierId <= 0) {
                Statement ft(db.handle(), "SELECT id FROM ticket_tiers WHERE event_id = ? ORDER BY price ASC LIMIT 1");
                ft.bindInt64(1, eventId);
                if (!ft.step()) return sendError(res, 400, "No ticket tier available");
                tierId = ft.colInt64(0);
            }

            Statement mp(db.handle(),
                "SELECT COALESCE(MAX(position), 0) + 1 FROM waitlist WHERE event_id = ? AND status = 'WAITING'");
            mp.bindInt64(1, eventId);
            if (mp.step()) pos = mp.colInt(0);

            Statement ins(db.handle(),
                "INSERT INTO waitlist (event_id, user_id, tier_id, position, status) VALUES (?, ?, ?, ?, 'WAITING')");
            ins.bindInt64(1, eventId);
            ins.bindInt64(2, user->id);
            ins.bindInt64(3, tierId);
            ins.bindInt(4, pos);
            ins.step();
            wid = db.lastInsertId();
        }

        createNotification(db, user->id, "Added to Waitlist",
                           "You are #" + std::to_string(pos) + " on the waitlist for '" + evTitle + "'.",
                           "INFO", "/registrations");
        logAudit(db, user->id, user->email, "WAITLIST_JOINED", "waitlist", wid,
                 {{"eventId", eventId}, {"position", pos}}, req.remote_addr);

        sendJson(res, 201, {{"id", wid}, {"position", pos}, {"message", "Added to waitlist"}});
    });

    // My registrations & waitlist
    svr.Get("/api/registrations/mine", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;

        nlohmann::json regs = nlohmann::json::array();
        nlohmann::json waitlists = nlohmann::json::array();

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(),
                "SELECT r.id, r.event_id, e.title, e.category, e.status, e.start_time, e.end_time, e.image_url, "
                "v.name, v.location, t.name, r.status, r.unit_price, r.discount_amount, r.total_paid, "
                "r.qr_code, r.registered_at, r.cancelled_at, "
                "c.id, c.checked_in_at, c.method "
                "FROM registrations r "
                "JOIN events e ON r.event_id = e.id "
                "JOIN venues v ON e.venue_id = v.id "
                "JOIN ticket_tiers t ON r.tier_id = t.id "
                "LEFT JOIN checkins c ON c.registration_id = r.id "
                "WHERE r.user_id = ? ORDER BY r.registered_at DESC, r.id DESC");
            s.bindInt64(1, user->id);
            while (s.step()) {
                regs.push_back({
                    {"id", s.colInt64(0)},
                    {"eventId", s.colInt64(1)},
                    {"eventTitle", s.colText(2)},
                    {"eventCategory", s.colText(3)},
                    {"eventStatus", s.colText(4)},
                    {"startTime", s.colText(5)},
                    {"endTime", s.colText(6)},
                    {"imageUrl", s.colText(7)},
                    {"venueName", s.colText(8)},
                    {"venueLocation", s.colText(9)},
                    {"tierName", s.colText(10)},
                    {"status", s.colText(11)},
                    {"unitPrice", s.colDouble(12)},
                    {"discountAmount", s.colDouble(13)},
                    {"totalPaid", s.colDouble(14)},
                    {"qrCode", s.colText(15)},
                    {"registeredAt", s.colText(16)},
                    {"cancelledAt", s.colText(17)},
                    {"checkedIn", !s.isNull(18)},
                    {"checkedInAt", s.colText(19)},
                    {"checkinMethod", s.colText(20)}
                });
            }

            Statement ws(db.handle(),
                "SELECT w.id, w.event_id, e.title, e.start_time, v.name, t.name, w.position, w.status, w.created_at "
                "FROM waitlist w "
                "JOIN events e ON w.event_id = e.id "
                "JOIN venues v ON e.venue_id = v.id "
                "JOIN ticket_tiers t ON w.tier_id = t.id "
                "WHERE w.user_id = ? ORDER BY w.created_at DESC");
            ws.bindInt64(1, user->id);
            while (ws.step()) {
                waitlists.push_back({
                    {"id", ws.colInt64(0)},
                    {"eventId", ws.colInt64(1)},
                    {"eventTitle", ws.colText(2)},
                    {"startTime", ws.colText(3)},
                    {"venueName", ws.colText(4)},
                    {"tierName", ws.colText(5)},
                    {"position", ws.colInt(6)},
                    {"status", ws.colText(7)},
                    {"createdAt", ws.colText(8)}
                });
            }
        }

        sendJson(res, 200, {{"registrations", regs}, {"waitlist", waitlists}});
    });

    // Cancel registration + AUTOMATIC WAITLIST PROMOTION
    svr.Post(R"(/api/registrations/(\d+)/cancel)", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;
        long long regId = std::stoll(req.matches[1]);

        long long eventId = 0;
        std::string eventTitle;
        std::optional<long long> promotedUserId;
        std::optional<long long> promotedRegId;
        std::string promotedQr;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            db.exec("BEGIN TRANSACTION;");
            try {
                Statement rs(db.handle(),
                    "SELECT r.user_id, r.event_id, r.tier_id, r.status, e.title "
                    "FROM registrations r JOIN events e ON r.event_id = e.id WHERE r.id = ?");
                rs.bindInt64(1, regId);
                if (!rs.step()) {
                    db.exec("ROLLBACK;");
                    return sendError(res, 404, "Registration not found");
                }
                long long ownerId = rs.colInt64(0);
                eventId = rs.colInt64(1);
                long long tierId = rs.colInt64(2);
                std::string curStatus = rs.colText(3);
                eventTitle = rs.colText(4);

                if (user->role != "ADMIN" && ownerId != user->id) {
                    db.exec("ROLLBACK;");
                    return sendError(res, 403, "Forbidden");
                }
                if (curStatus == "CANCELLED") {
                    db.exec("ROLLBACK;");
                    return sendError(res, 400, "Registration is already cancelled");
                }

                Statement upd(db.handle(),
                    "UPDATE registrations SET status = 'CANCELLED', cancelled_at = datetime('now') WHERE id = ?");
                upd.bindInt64(1, regId);
                upd.step();

                Statement td(db.handle(),
                    "UPDATE ticket_tiers SET quantity_sold = MAX(0, quantity_sold - 1) WHERE id = ?");
                td.bindInt64(1, tierId);
                td.step();

                // Check waitlist for automatic promotion
                Statement wl(db.handle(),
                    "SELECT id, user_id, tier_id FROM waitlist "
                    "WHERE event_id = ? AND status = 'WAITING' "
                    "ORDER BY position ASC, id ASC LIMIT 1");
                wl.bindInt64(1, eventId);
                if (wl.step()) {
                    long long wlId = wl.colInt64(0);
                    long long wUserId = wl.colInt64(1);
                    long long wTierId = wl.colInt64(2);

                    double price = 0.0;
                    Statement tp(db.handle(), "SELECT price FROM ticket_tiers WHERE id = ?");
                    tp.bindInt64(1, wTierId);
                    if (tp.step()) price = tp.colDouble(0);

                    promotedQr = "EF-" + std::to_string(eventId) + "-" + generateSecureToken(6);

                    Statement ins(db.handle(),
                        "INSERT INTO registrations (event_id, user_id, tier_id, status, quantity, unit_price, discount_amount, total_paid, qr_code) "
                        "VALUES (?, ?, ?, 'CONFIRMED', 1, ?, 0.0, ?, ?)");
                    ins.bindInt64(1, eventId);
                    ins.bindInt64(2, wUserId);
                    ins.bindInt64(3, wTierId);
                    ins.bindDouble(4, price);
                    ins.bindDouble(5, price);
                    ins.bindText(6, promotedQr);
                    ins.step();
                    promotedRegId = db.lastInsertId();
                    promotedUserId = wUserId;

                    Statement tu(db.handle(),
                        "UPDATE ticket_tiers SET quantity_sold = quantity_sold + 1 WHERE id = ?");
                    tu.bindInt64(1, wTierId);
                    tu.step();

                    Statement wu(db.handle(),
                        "UPDATE waitlist SET status = 'PROMOTED', promoted_at = datetime('now') WHERE id = ?");
                    wu.bindInt64(1, wlId);
                    wu.step();
                }

                db.exec("COMMIT;");
            } catch (...) {
                db.exec("ROLLBACK;");
                throw;
            }
        }

        logAudit(db, user->id, user->email, "REGISTRATION_CANCELLED", "registration", regId,
                 {{"eventId", eventId}}, req.remote_addr);

        if (promotedUserId.has_value()) {
            createNotification(db, *promotedUserId, "Waitlist Spot Promoted!",
                               "A spot opened up for '" + eventTitle + "'! You have been automatically registered. QR: " + promotedQr,
                               "PROMOTION", "/tickets");
            logAudit(db, *promotedUserId, "system", "WAITLIST_AUTO_PROMOTED", "registration", *promotedRegId,
                     {{"eventId", eventId}, {"qrCode", promotedQr}}, req.remote_addr);
        }

        sendJson(res, 200, {
            {"message", "Registration cancelled"},
            {"waitlistPromoted", promotedUserId.has_value()}
        });
    });

    // Check-in list for an event (STAFF, ORGANIZER, ADMIN)
    svr.Get(R"(/api/checkin/event/(\d+))", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"STAFF", "ORGANIZER", "ADMIN"});
        if (!user.has_value()) return;
        long long eventId = std::stoll(req.matches[1]);

        nlohmann::json attendees = nlohmann::json::array();
        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(),
            "SELECT r.id, r.user_id, u.name, u.email, t.name, r.qr_code, r.registered_at, "
            "c.id, c.checked_in_at, c.method "
            "FROM registrations r "
            "JOIN users u ON r.user_id = u.id "
            "JOIN ticket_tiers t ON r.tier_id = t.id "
            "LEFT JOIN checkins c ON c.registration_id = r.id "
            "WHERE r.event_id = ? AND r.status = 'CONFIRMED' "
            "ORDER BY u.name ASC");
        s.bindInt64(1, eventId);
        while (s.step()) {
            attendees.push_back({
                {"registrationId", s.colInt64(0)},
                {"userId", s.colInt64(1)},
                {"attendeeName", s.colText(2)},
                {"attendeeEmail", s.colText(3)},
                {"tierName", s.colText(4)},
                {"qrCode", s.colText(5)},
                {"registeredAt", s.colText(6)},
                {"checkedIn", !s.isNull(7)},
                {"checkedInAt", s.colText(8)},
                {"method", s.colText(9)}
            });
        }
        sendJson(res, 200, {{"attendees", attendees}});
    });

    // Perform QR / Manual Check-in (STAFF, ORGANIZER, ADMIN)
    svr.Post("/api/checkin", [&db](const httplib::Request& req, httplib::Response& res) {
        auto staff = requireRole(db, req, res, {"STAFF", "ORGANIZER", "ADMIN"});
        if (!staff.has_value()) return;

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        std::string qrCode = sanitizeText(body.value("qrCode", ""), 100);
        long long regIdParam = body.value("registrationId", 0LL);
        std::string method = body.value("method", qrCode.empty() ? "MANUAL" : "QR");
        if (method != "QR" && method != "MANUAL") method = "QR";

        if (qrCode.empty() && regIdParam <= 0) {
            return sendError(res, 400, "QR code or registrationId is required");
        }

        long long regId = 0, eventId = 0, attendeeId = 0;
        std::string attendeeName, attendeeEmail, eventTitle, tierName, eventStatus;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            std::string sql =
                "SELECT r.id, r.event_id, r.user_id, r.status, u.name, u.email, e.title, e.status, t.name "
                "FROM registrations r "
                "JOIN users u ON r.user_id = u.id "
                "JOIN events e ON r.event_id = e.id "
                "JOIN ticket_tiers t ON r.tier_id = t.id "
                "WHERE ";
            sql += !qrCode.empty() ? "r.qr_code = ?" : "r.id = ?";

            Statement s(db.handle(), sql);
            if (!qrCode.empty()) s.bindText(1, qrCode);
            else s.bindInt64(1, regIdParam);

            if (!s.step()) return sendError(res, 404, "Ticket not found");

            regId = s.colInt64(0);
            eventId = s.colInt64(1);
            attendeeId = s.colInt64(2);
            std::string regStatus = s.colText(3);
            attendeeName = s.colText(4);
            attendeeEmail = s.colText(5);
            eventTitle = s.colText(6);
            eventStatus = s.colText(7);
            tierName = s.colText(8);

            if (regStatus != "CONFIRMED") {
                return sendError(res, 400, "Cannot check in a cancelled registration");
            }
            if (eventStatus == "CANCELLED") {
                return sendError(res, 400, "Cannot check in to a cancelled event");
            }

            // Duplicate check-in prevention
            Statement dup(db.handle(), "SELECT checked_in_at, method FROM checkins WHERE registration_id = ?");
            dup.bindInt64(1, regId);
            if (dup.step()) {
                return sendJson(res, 409, {
                    {"error", "Duplicate check-in prevented: already checked in at " + dup.colText(0)},
                    {"alreadyCheckedIn", true},
                    {"checkedInAt", dup.colText(0)},
                    {"method", dup.colText(1)},
                    {"attendeeName", attendeeName},
                    {"eventTitle", eventTitle}
                });
            }

            Statement ins(db.handle(),
                "INSERT INTO checkins (registration_id, event_id, user_id, staff_id, method) VALUES (?, ?, ?, ?, ?)");
            ins.bindInt64(1, regId);
            ins.bindInt64(2, eventId);
            ins.bindInt64(3, attendeeId);
            ins.bindInt64(4, staff->id);
            ins.bindText(5, method);
            ins.step();
        }

        logAudit(db, staff->id, staff->email, "CHECKIN_COMPLETED", "checkin", regId,
                 {{"eventId", eventId}, {"attendee", attendeeEmail}, {"method", method}}, req.remote_addr);

        sendJson(res, 200, {
            {"message", "Check-in successful"},
            {"registrationId", regId},
            {"attendeeName", attendeeName},
            {"attendeeEmail", attendeeEmail},
            {"eventTitle", eventTitle},
            {"tierName", tierName},
            {"method", method}
        });
    });
}

} // namespace eventflow
