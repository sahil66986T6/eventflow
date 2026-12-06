#include "eventflow/routes.hpp"
#include "eventflow/auth.hpp"
#include "json.hpp"
#include <algorithm>
#include <cctype>
#include <set>

namespace eventflow {

namespace {

std::string makeSlug(const std::string& title) {
    std::string s;
    for (char c : title) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            s += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        } else if (c == ' ' || c == '-' || c == '_') {
            if (!s.empty() && s.back() != '-') s += '-';
        }
    }
    if (s.empty()) s = "event";
    return s + "-" + generateSecureToken(3);
}

bool isValidLifecycleTransition(const std::string& from, const std::string& to) {
    if (from == to) return true;
    if (from == "DRAFT") return to == "PUBLISHED" || to == "CANCELLED";
    if (from == "PUBLISHED") return to == "ONGOING" || to == "COMPLETED" || to == "CANCELLED";
    if (from == "ONGOING") return to == "COMPLETED" || to == "CANCELLED";
    return false; // COMPLETED and CANCELLED are terminal
}

nlohmann::json findSchedulingConflicts(Database& db, long long excludeEventId, long long venueId,
                                       const std::string& speaker, const std::vector<std::string>& resources,
                                       const std::string& startTime, const std::string& endTime) {
    nlohmann::json conflicts = nlohmann::json::array();
    if (startTime.empty() || endTime.empty()) return conflicts;

    Statement s(db.handle(),
        "SELECT id, title, venue_id, speaker_name, resources_json, start_time, end_time "
        "FROM events "
        "WHERE id != ? AND status != 'CANCELLED' AND start_time < ? AND end_time > ?");
    s.bindInt64(1, excludeEventId);
    s.bindText(2, endTime);
    s.bindText(3, startTime);

    std::set<std::string> reqRes(resources.begin(), resources.end());
    std::string spLower = speaker;
    std::transform(spLower.begin(), spLower.end(), spLower.begin(), ::tolower);

    while (s.step()) {
        long long eid = s.colInt64(0);
        std::string title = s.colText(1);
        long long vId = s.colInt64(2);
        std::string evSpeaker = s.colText(3);
        std::string evResJson = s.colText(4);
        std::string evStart = s.colText(5);
        std::string evEnd = s.colText(6);

        if (venueId > 0 && vId == venueId) {
            conflicts.push_back({
                {"type", "VENUE"},
                {"eventId", eid},
                {"eventTitle", title},
                {"startTime", evStart},
                {"endTime", evEnd},
                {"message", "Venue is already booked for '" + title + "'"}
            });
        }

        if (!spLower.empty() && !evSpeaker.empty()) {
            std::string evSpLower = evSpeaker;
            std::transform(evSpLower.begin(), evSpLower.end(), evSpLower.begin(), ::tolower);
            if (spLower == evSpLower) {
                conflicts.push_back({
                    {"type", "SPEAKER"},
                    {"eventId", eid},
                    {"eventTitle", title},
                    {"startTime", evStart},
                    {"endTime", evEnd},
                    {"message", "Speaker '" + speaker + "' is already scheduled at '" + title + "'"}
                });
            }
        }

        if (!reqRes.empty()) {
            try {
                auto arr = nlohmann::json::parse(evResJson);
                if (arr.is_array()) {
                    for (const auto& r : arr) {
                        std::string rName = r.get<std::string>();
                        if (reqRes.count(rName)) {
                            conflicts.push_back({
                                {"type", "RESOURCE"},
                                {"resource", rName},
                                {"eventId", eid},
                                {"eventTitle", title},
                                {"startTime", evStart},
                                {"endTime", evEnd},
                                {"message", "Resource '" + rName + "' is already allocated to '" + title + "'"}
                            });
                        }
                    }
                }
            } catch (...) {}
        }
    }
    return conflicts;
}

nlohmann::json buildTierArray(Database& db, long long eventId) {
    nlohmann::json tiers = nlohmann::json::array();
    Statement ts(db.handle(),
        "SELECT id, name, description, price, quantity_total, quantity_sold "
        "FROM ticket_tiers WHERE event_id = ? ORDER BY price ASC");
    ts.bindInt64(1, eventId);
    while (ts.step()) {
        int total = ts.colInt(4);
        int sold = ts.colInt(5);
        tiers.push_back({
            {"id", ts.colInt64(0)},
            {"name", ts.colText(1)},
            {"description", ts.colText(2)},
            {"price", ts.colDouble(3)},
            {"quantityTotal", total},
            {"quantitySold", sold},
            {"available", std::max(0, total - sold)}
        });
    }
    return tiers;
}

std::string defaultImageForCategory(const std::string& cat) {
    if (cat == "Technology") return "/images/events/tech.svg";
    if (cat == "Business") return "/images/events/business.svg";
    if (cat == "Design") return "/images/events/design.svg";
    if (cat == "Science") return "/images/events/science.svg";
    if (cat == "Music & Arts") return "/images/events/music.svg";
    if (cat == "Workshop") return "/images/events/workshop.svg";
    if (cat == "Networking") return "/images/events/networking.svg";
    return "/images/events/tech.svg";
}

} // namespace

void registerEventRoutes(httplib::Server& svr, Database& db) {
    // List events
    svr.Get("/api/events", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = authenticateRequest(db, req);
        std::string search = req.has_param("search") ? req.get_param_value("search") : "";
        std::string category = req.has_param("category") ? req.get_param_value("category") : "";
        std::string status = req.has_param("status") ? req.get_param_value("status") : "";
        std::string mine = req.has_param("mine") ? req.get_param_value("mine") : "";

        nlohmann::json events = nlohmann::json::array();
        std::lock_guard<std::mutex> lock(db.mutex());

        std::string sql =
            "SELECT e.id, e.title, e.slug, e.description, e.category, e.status, "
            "e.organizer_id, u.name, e.venue_id, v.name, v.location, v.capacity, "
            "e.speaker_name, e.resources_json, e.start_time, e.end_time, "
            "e.max_capacity, e.image_url, e.is_featured, e.created_at, "
            "COALESCE((SELECT SUM(t.quantity_sold) FROM ticket_tiers t WHERE t.event_id = e.id), 0) AS total_sold, "
            "COALESCE((SELECT MIN(t.price) FROM ticket_tiers t WHERE t.event_id = e.id), 0) AS min_price, "
            "COALESCE((SELECT COUNT(*) FROM waitlist w WHERE w.event_id = e.id AND w.status = 'WAITING'), 0) AS waitlist_count "
            "FROM events e "
            "JOIN users u ON e.organizer_id = u.id "
            "JOIN venues v ON e.venue_id = v.id "
            "WHERE 1=1 ";

        // Non-admin/non-organizer public view hides DRAFT unless requested by owner/admin
        bool isPrivileged = user.has_value() && (user->role == "ADMIN" || user->role == "ORGANIZER" || user->role == "STAFF");
        if (!isPrivileged && status.empty()) {
            sql += "AND e.status IN ('PUBLISHED','ONGOING','COMPLETED','CANCELLED') ";
        }
        if (!category.empty() && category != "ALL") {
            sql += "AND e.category = ? ";
        }
        if (!status.empty() && status != "ALL") {
            sql += "AND e.status = ? ";
        }
        if (mine == "true" && user.has_value()) {
            sql += "AND e.organizer_id = ? ";
        }
        if (!search.empty()) {
            sql += "AND (e.title LIKE ? OR e.description LIKE ? OR e.speaker_name LIKE ? OR v.name LIKE ?) ";
        }
        sql += "ORDER BY CASE e.status WHEN 'ONGOING' THEN 0 WHEN 'PUBLISHED' THEN 1 WHEN 'DRAFT' THEN 2 WHEN 'COMPLETED' THEN 3 ELSE 4 END, e.start_time ASC";

        Statement s(db.handle(), sql);
        int idx = 1;
        if (!category.empty() && category != "ALL") s.bindText(idx++, category);
        if (!status.empty() && status != "ALL") s.bindText(idx++, status);
        if (mine == "true" && user.has_value()) s.bindInt64(idx++, user->id);
        if (!search.empty()) {
            std::string pat = "%" + search + "%";
            s.bindText(idx++, pat);
            s.bindText(idx++, pat);
            s.bindText(idx++, pat);
            s.bindText(idx++, pat);
        }

        while (s.step()) {
            long long eid = s.colInt64(0);
            nlohmann::json resArr = nlohmann::json::array();
            try { resArr = nlohmann::json::parse(s.colText(13)); } catch (...) {}
            int maxCap = s.colInt(16);
            int sold = s.colInt(20);

            events.push_back({
                {"id", eid},
                {"title", s.colText(1)},
                {"slug", s.colText(2)},
                {"description", s.colText(3)},
                {"category", s.colText(4)},
                {"status", s.colText(5)},
                {"organizerId", s.colInt64(6)},
                {"organizerName", s.colText(7)},
                {"venueId", s.colInt64(8)},
                {"venueName", s.colText(9)},
                {"venueLocation", s.colText(10)},
                {"venueCapacity", s.colInt(11)},
                {"speakerName", s.colText(12)},
                {"resources", resArr},
                {"startTime", s.colText(14)},
                {"endTime", s.colText(15)},
                {"maxCapacity", maxCap},
                {"imageUrl", s.colText(17)},
                {"isFeatured", s.colInt(18) == 1},
                {"createdAt", s.colText(19)},
                {"totalSold", sold},
                {"spotsRemaining", std::max(0, maxCap - sold)},
                {"minPrice", s.colDouble(21)},
                {"waitlistCount", s.colInt(22)},
                {"tiers", buildTierArray(db, eid)}
            });
        }

        sendJson(res, 200, {{"events", events}});
    });

    // Get single event
    svr.Get(R"(/api/events/(\d+))", [&db](const httplib::Request& req, httplib::Response& res) {
        long long eid = std::stoll(req.matches[1]);
        auto user = authenticateRequest(db, req);

        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(),
            "SELECT e.id, e.title, e.slug, e.description, e.category, e.status, "
            "e.organizer_id, u.name, e.venue_id, v.name, v.location, v.address, v.capacity, "
            "e.speaker_name, e.resources_json, e.start_time, e.end_time, "
            "e.max_capacity, e.image_url, e.is_featured, e.created_at, "
            "COALESCE((SELECT SUM(t.quantity_sold) FROM ticket_tiers t WHERE t.event_id = e.id), 0), "
            "COALESCE((SELECT COUNT(*) FROM waitlist w WHERE w.event_id = e.id AND w.status = 'WAITING'), 0) "
            "FROM events e "
            "JOIN users u ON e.organizer_id = u.id "
            "JOIN venues v ON e.venue_id = v.id "
            "WHERE e.id = ?");
        s.bindInt64(1, eid);
        if (!s.step()) return sendError(res, 404, "Event not found");

        nlohmann::json resArr = nlohmann::json::array();
        try { resArr = nlohmann::json::parse(s.colText(14)); } catch (...) {}
        int maxCap = s.colInt(17);
        int sold = s.colInt(21);

        nlohmann::json ev = {
            {"id", s.colInt64(0)},
            {"title", s.colText(1)},
            {"slug", s.colText(2)},
            {"description", s.colText(3)},
            {"category", s.colText(4)},
            {"status", s.colText(5)},
            {"organizerId", s.colInt64(6)},
            {"organizerName", s.colText(7)},
            {"venueId", s.colInt64(8)},
            {"venueName", s.colText(9)},
            {"venueLocation", s.colText(10)},
            {"venueAddress", s.colText(11)},
            {"venueCapacity", s.colInt(12)},
            {"speakerName", s.colText(13)},
            {"resources", resArr},
            {"startTime", s.colText(15)},
            {"endTime", s.colText(16)},
            {"maxCapacity", maxCap},
            {"imageUrl", s.colText(18)},
            {"isFeatured", s.colInt(19) == 1},
            {"createdAt", s.colText(20)},
            {"totalSold", sold},
            {"spotsRemaining", std::max(0, maxCap - sold)},
            {"waitlistCount", s.colInt(22)},
            {"tiers", buildTierArray(db, eid)}
        };

        if (user.has_value()) {
            Statement rs(db.handle(),
                "SELECT id, qr_code, status FROM registrations WHERE event_id = ? AND user_id = ? AND status = 'CONFIRMED' LIMIT 1");
            rs.bindInt64(1, eid);
            rs.bindInt64(2, user->id);
            if (rs.step()) {
                ev["myRegistration"] = {
                    {"id", rs.colInt64(0)},
                    {"qrCode", rs.colText(1)},
                    {"status", rs.colText(2)}
                };
            }
            Statement ws(db.handle(),
                "SELECT id, position FROM waitlist WHERE event_id = ? AND user_id = ? AND status = 'WAITING' LIMIT 1");
            ws.bindInt64(1, eid);
            ws.bindInt64(2, user->id);
            if (ws.step()) {
                ev["myWaitlist"] = {
                    {"id", ws.colInt64(0)},
                    {"position", ws.colInt(1)}
                };
            }
        }

        sendJson(res, 200, {{"event", ev}});
    });

    // Check scheduling conflicts & room-size recommendations
    svr.Post("/api/events/check-conflicts", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        long long excludeId = body.value("excludeEventId", 0LL);
        long long venueId = body.value("venueId", 0LL);
        std::string speaker = sanitizeText(body.value("speakerName", ""), 120);
        std::string startTime = body.value("startTime", "");
        std::string endTime = body.value("endTime", "");
        int expectedCap = body.value("expectedCapacity", 50);
        std::vector<std::string> resources;
        if (body.contains("resources") && body["resources"].is_array()) {
            for (const auto& r : body["resources"]) {
                if (r.is_string()) resources.push_back(r.get<std::string>());
            }
        }

        std::lock_guard<std::mutex> lock(db.mutex());
        auto conflicts = findSchedulingConflicts(db, excludeId, venueId, speaker, resources, startTime, endTime);

        // Room-size recommendations
        nlohmann::json recommendedVenues = nlohmann::json::array();
        Statement vs(db.handle(), "SELECT id, name, location, capacity, hourly_rate FROM venues WHERE is_active = 1 ORDER BY capacity ASC");
        while (vs.step()) {
            long long vid = vs.colInt64(0);
            int vcap = vs.colInt(3);
            auto vConflicts = findSchedulingConflicts(db, excludeId, vid, "", {}, startTime, endTime);
            bool fits = vcap >= expectedCap;
            bool available = vConflicts.empty();
            recommendedVenues.push_back({
                {"id", vid},
                {"name", vs.colText(1)},
                {"location", vs.colText(2)},
                {"capacity", vcap},
                {"hourlyRate", vs.colDouble(4)},
                {"fitsCapacity", fits},
                {"available", available},
                {"recommended", fits && available}
            });
        }

        sendJson(res, 200, {
            {"hasConflicts", !conflicts.empty()},
            {"conflicts", conflicts},
            {"recommendedVenues", recommendedVenues}
        });
    });

    // Create event
    svr.Post("/api/events", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON payload");
        }

        std::string title = sanitizeText(body.value("title", ""), 160);
        std::string desc = sanitizeText(body.value("description", ""), 3000);
        std::string category = sanitizeText(body.value("category", "Technology"), 60);
        std::string status = body.value("status", "DRAFT");
        long long venueId = body.value("venueId", 0LL);
        std::string speaker = sanitizeText(body.value("speakerName", ""), 120);
        std::string startTime = body.value("startTime", "");
        std::string endTime = body.value("endTime", "");
        int maxCap = body.value("maxCapacity", 0);
        std::string imageUrl = sanitizeText(body.value("imageUrl", ""), 300);
        bool isFeatured = body.value("isFeatured", false);

        if (title.size() < 3) return sendError(res, 400, "Event title must be at least 3 characters");
        if (desc.size() < 10) return sendError(res, 400, "Description must be at least 10 characters");
        if (venueId <= 0) return sendError(res, 400, "Valid venue is required");
        if (startTime.empty() || endTime.empty() || endTime <= startTime) {
            return sendError(res, 400, "End time must be after start time");
        }
        if (maxCap <= 0) return sendError(res, 400, "Max capacity must be positive");
        if (status != "DRAFT" && status != "PUBLISHED") {
            return sendError(res, 400, "New events can only start as DRAFT or PUBLISHED");
        }
        if (imageUrl.empty()) imageUrl = defaultImageForCategory(category);

        std::vector<std::string> resources;
        if (body.contains("resources") && body["resources"].is_array()) {
            for (const auto& r : body["resources"]) {
                if (r.is_string()) resources.push_back(sanitizeText(r.get<std::string>(), 80));
            }
        }

        long long newEventId = 0;
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            // Validate venue capacity
            Statement vs(db.handle(), "SELECT capacity FROM venues WHERE id = ? AND is_active = 1");
            vs.bindInt64(1, venueId);
            if (!vs.step()) return sendError(res, 404, "Selected venue not found");
            int venueCap = vs.colInt(0);
            if (maxCap > venueCap) {
                return sendError(res, 400, "Event max capacity (" + std::to_string(maxCap) +
                                           ") exceeds venue capacity (" + std::to_string(venueCap) + ")");
            }

            // Check scheduling conflicts
            auto conflicts = findSchedulingConflicts(db, 0, venueId, speaker, resources, startTime, endTime);
            if (!conflicts.empty()) {
                return sendJson(res, 409, {
                    {"error", conflicts[0]["message"].get<std::string>()},
                    {"conflicts", conflicts}
                });
            }

            std::string slug = makeSlug(title);
            Statement ins(db.handle(),
                "INSERT INTO events (title, slug, description, category, status, organizer_id, venue_id, "
                "speaker_name, resources_json, start_time, end_time, max_capacity, image_url, is_featured) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
            ins.bindText(1, title);
            ins.bindText(2, slug);
            ins.bindText(3, desc);
            ins.bindText(4, category);
            ins.bindText(5, status);
            ins.bindInt64(6, user->id);
            ins.bindInt64(7, venueId);
            ins.bindText(8, speaker);
            ins.bindText(9, nlohmann::json(resources).dump());
            ins.bindText(10, startTime);
            ins.bindText(11, endTime);
            ins.bindInt(12, maxCap);
            ins.bindText(13, imageUrl);
            ins.bindInt(14, isFeatured ? 1 : 0);
            ins.step();
            newEventId = db.lastInsertId();

            // Create tiers
            if (body.contains("tiers") && body["tiers"].is_array() && !body["tiers"].empty()) {
                for (const auto& t : body["tiers"]) {
                    std::string tName = sanitizeText(t.value("name", "Standard"), 80);
                    std::string tDesc = sanitizeText(t.value("description", ""), 200);
                    double price = std::max(0.0, t.value("price", 0.0));
                    int qty = std::max(1, t.value("quantityTotal", maxCap));
                    Statement ts(db.handle(),
                        "INSERT INTO ticket_tiers (event_id, name, description, price, quantity_total) VALUES (?, ?, ?, ?, ?)");
                    ts.bindInt64(1, newEventId);
                    ts.bindText(2, tName);
                    ts.bindText(3, tDesc);
                    ts.bindDouble(4, price);
                    ts.bindInt(5, qty);
                    ts.step();
                }
            } else {
                Statement ts(db.handle(),
                    "INSERT INTO ticket_tiers (event_id, name, description, price, quantity_total) VALUES (?, 'General Admission', 'Standard event pass', 49.0, ?)");
                ts.bindInt64(1, newEventId);
                ts.bindInt(2, maxCap);
                ts.step();
            }
        }

        logAudit(db, user->id, user->email, "EVENT_CREATED", "event", newEventId,
                 {{"title", title}, {"status", status}}, req.remote_addr);

        sendJson(res, 201, {{"id", newEventId}, {"message", "Event created successfully"}});
    });

    // Update event
    svr.Put(R"(/api/events/(\d+))", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;
        long long eid = std::stoll(req.matches[1]);

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON payload");
        }

        std::string title = sanitizeText(body.value("title", ""), 160);
        std::string desc = sanitizeText(body.value("description", ""), 3000);
        std::string category = sanitizeText(body.value("category", "Technology"), 60);
        std::string newStatus = body.value("status", "");
        long long venueId = body.value("venueId", 0LL);
        std::string speaker = sanitizeText(body.value("speakerName", ""), 120);
        std::string startTime = body.value("startTime", "");
        std::string endTime = body.value("endTime", "");
        int maxCap = body.value("maxCapacity", 0);
        std::string imageUrl = sanitizeText(body.value("imageUrl", ""), 300);

        if (title.size() < 3 || desc.size() < 10 || venueId <= 0 || maxCap <= 0 || endTime <= startTime) {
            return sendError(res, 400, "Invalid event fields");
        }

        std::vector<std::string> resources;
        if (body.contains("resources") && body["resources"].is_array()) {
            for (const auto& r : body["resources"]) {
                if (r.is_string()) resources.push_back(sanitizeText(r.get<std::string>(), 80));
            }
        }

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement cur(db.handle(), "SELECT organizer_id, status FROM events WHERE id = ?");
            cur.bindInt64(1, eid);
            if (!cur.step()) return sendError(res, 404, "Event not found");
            long long ownerId = cur.colInt64(0);
            std::string curStatus = cur.colText(1);

            if (user->role != "ADMIN" && ownerId != user->id) {
                return sendError(res, 403, "You can only edit your own events");
            }
            if (newStatus.empty()) newStatus = curStatus;
            if (!isValidLifecycleTransition(curStatus, newStatus)) {
                return sendError(res, 400, "Invalid lifecycle transition from " + curStatus + " to " + newStatus);
            }

            Statement vs(db.handle(), "SELECT capacity FROM venues WHERE id = ?");
            vs.bindInt64(1, venueId);
            if (!vs.step()) return sendError(res, 404, "Venue not found");
            if (maxCap > vs.colInt(0)) {
                return sendError(res, 400, "Max capacity exceeds venue capacity");
            }

            if (newStatus != "CANCELLED") {
                auto conflicts = findSchedulingConflicts(db, eid, venueId, speaker, resources, startTime, endTime);
                if (!conflicts.empty()) {
                    return sendJson(res, 409, {
                        {"error", conflicts[0]["message"].get<std::string>()},
                        {"conflicts", conflicts}
                    });
                }
            }

            if (imageUrl.empty()) imageUrl = defaultImageForCategory(category);

            Statement upd(db.handle(),
                "UPDATE events SET title=?, description=?, category=?, status=?, venue_id=?, speaker_name=?, "
                "resources_json=?, start_time=?, end_time=?, max_capacity=?, image_url=?, updated_at=datetime('now') "
                "WHERE id=?");
            upd.bindText(1, title);
            upd.bindText(2, desc);
            upd.bindText(3, category);
            upd.bindText(4, newStatus);
            upd.bindInt64(5, venueId);
            upd.bindText(6, speaker);
            upd.bindText(7, nlohmann::json(resources).dump());
            upd.bindText(8, startTime);
            upd.bindText(9, endTime);
            upd.bindInt(10, maxCap);
            upd.bindText(11, imageUrl);
            upd.bindInt64(12, eid);
            upd.step();
        }

        logAudit(db, user->id, user->email, "EVENT_UPDATED", "event", eid, {{"title", title}}, req.remote_addr);
        sendJson(res, 200, {{"message", "Event updated successfully"}});
    });

    // Publish event
    svr.Post(R"(/api/events/(\d+)/publish)", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;
        long long eid = std::stoll(req.matches[1]);
        std::string title;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement cur(db.handle(),
                "SELECT organizer_id, status, title, venue_id, speaker_name, resources_json, start_time, end_time "
                "FROM events WHERE id = ?");
            cur.bindInt64(1, eid);
            if (!cur.step()) return sendError(res, 404, "Event not found");
            if (user->role != "ADMIN" && cur.colInt64(0) != user->id) {
                return sendError(res, 403, "Forbidden");
            }
            std::string curStatus = cur.colText(1);
            title = cur.colText(2);
            if (!isValidLifecycleTransition(curStatus, "PUBLISHED")) {
                return sendError(res, 400, "Cannot publish event from status " + curStatus);
            }
            std::vector<std::string> resVec;
            try {
                auto arr = nlohmann::json::parse(cur.colText(5));
                for (const auto& r : arr) resVec.push_back(r.get<std::string>());
            } catch (...) {}

            auto conflicts = findSchedulingConflicts(db, eid, cur.colInt64(3), cur.colText(4), resVec, cur.colText(6), cur.colText(7));
            if (!conflicts.empty()) {
                return sendJson(res, 409, {{"error", conflicts[0]["message"].get<std::string>()}, {"conflicts", conflicts}});
            }

            Statement upd(db.handle(), "UPDATE events SET status = 'PUBLISHED', updated_at = datetime('now') WHERE id = ?");
            upd.bindInt64(1, eid);
            upd.step();
        }

        logAudit(db, user->id, user->email, "EVENT_PUBLISHED", "event", eid, {{"title", title}}, req.remote_addr);
        sendJson(res, 200, {{"message", "Event published"}});
    });

    // Cancel event
    svr.Post(R"(/api/events/(\d+)/cancel)", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;
        long long eid = std::stoll(req.matches[1]);

        std::string title;
        std::vector<long long> affectedUsers;

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement cur(db.handle(), "SELECT organizer_id, status, title FROM events WHERE id = ?");
            cur.bindInt64(1, eid);
            if (!cur.step()) return sendError(res, 404, "Event not found");
            if (user->role != "ADMIN" && cur.colInt64(0) != user->id) {
                return sendError(res, 403, "Forbidden");
            }
            std::string curStatus = cur.colText(1);
            title = cur.colText(2);
            if (!isValidLifecycleTransition(curStatus, "CANCELLED")) {
                return sendError(res, 400, "Cannot cancel event from status " + curStatus);
            }

            Statement upd(db.handle(), "UPDATE events SET status = 'CANCELLED', updated_at = datetime('now') WHERE id = ?");
            upd.bindInt64(1, eid);
            upd.step();

            Statement ru(db.handle(), "SELECT DISTINCT user_id FROM registrations WHERE event_id = ? AND status = 'CONFIRMED'");
            ru.bindInt64(1, eid);
            while (ru.step()) affectedUsers.push_back(ru.colInt64(0));
        }

        for (long long uid : affectedUsers) {
            createNotification(db, uid, "Event Cancelled",
                               "'" + title + "' has been cancelled by the organizer.",
                               "WARNING", "/registrations");
        }
        logAudit(db, user->id, user->email, "EVENT_CANCELLED", "event", eid, {{"title", title}}, req.remote_addr);
        sendJson(res, 200, {{"message", "Event cancelled"}});
    });

    // List venues
    svr.Get("/api/venues", [&db](const httplib::Request&, httplib::Response& res) {
        nlohmann::json venues = nlohmann::json::array();
        std::lock_guard<std::mutex> lock(db.mutex());
        Statement s(db.handle(),
            "SELECT id, name, location, address, capacity, amenities_json, hourly_rate, description, image_url, is_active, "
            "(SELECT COUNT(*) FROM events e WHERE e.venue_id = venues.id AND e.status != 'CANCELLED') AS event_count "
            "FROM venues WHERE is_active = 1 ORDER BY capacity ASC");
        while (s.step()) {
            nlohmann::json am = nlohmann::json::array();
            try { am = nlohmann::json::parse(s.colText(5)); } catch (...) {}
            venues.push_back({
                {"id", s.colInt64(0)},
                {"name", s.colText(1)},
                {"location", s.colText(2)},
                {"address", s.colText(3)},
                {"capacity", s.colInt(4)},
                {"amenities", am},
                {"hourlyRate", s.colDouble(6)},
                {"description", s.colText(7)},
                {"imageUrl", s.colText(8)},
                {"isActive", s.colInt(9) == 1},
                {"eventCount", s.colInt(10)}
            });
        }
        sendJson(res, 200, {{"venues", venues}});
    });

    // Create venue
    svr.Post("/api/venues", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        std::string name = sanitizeText(body.value("name", ""), 120);
        std::string location = sanitizeText(body.value("location", ""), 160);
        std::string address = sanitizeText(body.value("address", ""), 200);
        int capacity = body.value("capacity", 0);
        double rate = body.value("hourlyRate", 0.0);
        std::string desc = sanitizeText(body.value("description", ""), 500);
        nlohmann::json amenities = body.contains("amenities") && body["amenities"].is_array()
                                       ? body["amenities"] : nlohmann::json::array();

        if (name.size() < 2 || location.empty() || capacity <= 0) {
            return sendError(res, 400, "Name, location, and positive capacity are required");
        }

        long long vid = 0;
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement chk(db.handle(), "SELECT id FROM venues WHERE name = ?");
            chk.bindText(1, name);
            if (chk.step()) return sendError(res, 409, "A venue with this name already exists");

            Statement ins(db.handle(),
                "INSERT INTO venues (name, location, address, capacity, amenities_json, hourly_rate, description, image_url) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, '/images/events/business.svg')");
            ins.bindText(1, name);
            ins.bindText(2, location);
            ins.bindText(3, address);
            ins.bindInt(4, capacity);
            ins.bindText(5, amenities.dump());
            ins.bindDouble(6, rate);
            ins.bindText(7, desc);
            ins.step();
            vid = db.lastInsertId();
        }

        logAudit(db, user->id, user->email, "VENUE_CREATED", "venue", vid, {{"name", name}}, req.remote_addr);
        sendJson(res, 201, {{"id", vid}, {"message", "Venue created"}});
    });

    // Update venue
    svr.Put(R"(/api/venues/(\d+))", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireRole(db, req, res, {"ADMIN", "ORGANIZER"});
        if (!user.has_value()) return;
        long long vid = std::stoll(req.matches[1]);

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        std::string name = sanitizeText(body.value("name", ""), 120);
        std::string location = sanitizeText(body.value("location", ""), 160);
        std::string address = sanitizeText(body.value("address", ""), 200);
        int capacity = body.value("capacity", 0);
        double rate = body.value("hourlyRate", 0.0);
        std::string desc = sanitizeText(body.value("description", ""), 500);
        nlohmann::json amenities = body.contains("amenities") && body["amenities"].is_array()
                                       ? body["amenities"] : nlohmann::json::array();

        if (name.size() < 2 || location.empty() || capacity <= 0) {
            return sendError(res, 400, "Valid name, location, and capacity are required");
        }

        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement upd(db.handle(),
                "UPDATE venues SET name=?, location=?, address=?, capacity=?, amenities_json=?, hourly_rate=?, description=? WHERE id=?");
            upd.bindText(1, name);
            upd.bindText(2, location);
            upd.bindText(3, address);
            upd.bindInt(4, capacity);
            upd.bindText(5, amenities.dump());
            upd.bindDouble(6, rate);
            upd.bindText(7, desc);
            upd.bindInt64(8, vid);
            upd.step();
        }

        logAudit(db, user->id, user->email, "VENUE_UPDATED", "venue", vid, {{"name", name}}, req.remote_addr);
        sendJson(res, 200, {{"message", "Venue updated"}});
    });

    // Personalized event recommendations
    svr.Get("/api/recommendations", [&db](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;

        std::lock_guard<std::mutex> lock(db.mutex());
        // Gather user's preferred categories from past/current registrations
        std::set<std::string> favCats;
        {
            Statement cs(db.handle(),
                "SELECT DISTINCT e.category FROM registrations r "
                "JOIN events e ON r.event_id = e.id "
                "WHERE r.user_id = ? AND r.status = 'CONFIRMED'");
            cs.bindInt64(1, user->id);
            while (cs.step()) favCats.insert(cs.colText(0));
        }

        nlohmann::json recs = nlohmann::json::array();
        Statement es(db.handle(),
            "SELECT e.id, e.title, e.description, e.category, e.status, e.start_time, e.end_time, "
            "e.max_capacity, e.image_url, v.name, v.location, "
            "COALESCE((SELECT SUM(t.quantity_sold) FROM ticket_tiers t WHERE t.event_id = e.id), 0) AS sold, "
            "COALESCE((SELECT MIN(t.price) FROM ticket_tiers t WHERE t.event_id = e.id), 0) AS min_price "
            "FROM events e "
            "JOIN venues v ON e.venue_id = v.id "
            "WHERE e.status IN ('PUBLISHED','ONGOING') "
            "AND e.id NOT IN (SELECT event_id FROM registrations WHERE user_id = ? AND status = 'CONFIRMED') "
            "ORDER BY e.is_featured DESC, sold DESC, e.start_time ASC LIMIT 12");
        es.bindInt64(1, user->id);

        while (es.step()) {
            std::string cat = es.colText(3);
            int maxCap = es.colInt(7);
            int sold = es.colInt(11);
            bool matchesInterest = favCats.count(cat) > 0;
            std::string reason = matchesInterest
                ? "Matches your interest in " + cat
                : (sold > 0 ? "Popular upcoming event" : "Featured curated event");

            recs.push_back({
                {"id", es.colInt64(0)},
                {"title", es.colText(1)},
                {"description", es.colText(2)},
                {"category", cat},
                {"status", es.colText(4)},
                {"startTime", es.colText(5)},
                {"endTime", es.colText(6)},
                {"maxCapacity", maxCap},
                {"imageUrl", es.colText(8)},
                {"venueName", es.colText(9)},
                {"venueLocation", es.colText(10)},
                {"totalSold", sold},
                {"spotsRemaining", std::max(0, maxCap - sold)},
                {"minPrice", es.colDouble(12)},
                {"reason", reason},
                {"matchScore", matchesInterest ? 95 : 78}
            });
        }

        sendJson(res, 200, {{"recommendations", recs}});
    });
}

} // namespace eventflow
