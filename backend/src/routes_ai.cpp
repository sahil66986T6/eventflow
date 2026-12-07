#include "eventflow/routes.hpp"
#include "eventflow/auth.hpp"
#include "json.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <optional>
#include <sstream>
#include <thread>
#include <vector>

namespace eventflow {

namespace {

std::optional<std::string> extractGeminiText(const std::string& body) {
    auto gJson = nlohmann::json::parse(body);
    if (!gJson.contains("candidates") || !gJson["candidates"].is_array() || gJson["candidates"].empty()) {
        return std::nullopt;
    }
    const auto& cand = gJson["candidates"][0];
    if (!cand.contains("content") || !cand["content"].contains("parts") || !cand["content"]["parts"].is_array()) {
        return std::nullopt;
    }
    for (const auto& part : cand["content"]["parts"]) {
        // Ignore thoughtSignature / thought parts and extract only the text part
        if (part.contains("thought") && part["thought"].is_boolean() && part["thought"].get<bool>()) {
            continue;
        }
        if (part.contains("text") && part["text"].is_string()) {
            std::string txt = part["text"].get<std::string>();
            if (!txt.empty()) return txt;
        }
    }
    return std::nullopt;
}

std::optional<std::string> callGeminiModel(const std::string& model,
                                           const std::string& apiKey,
                                           const nlohmann::json& payload,
                                           int& outStatus) {
    httplib::SSLClient cli("generativelanguage.googleapis.com", 443);
    cli.set_connection_timeout(5, 0);
    cli.set_read_timeout(20, 0);

    std::string path = "/v1beta/models/" + model + ":generateContent?key=" + apiKey;
    auto gRes = cli.Post(path.c_str(), payload.dump(), "application/json");
    if (!gRes) {
        outStatus = 0;
        std::cerr << "[EventFlow][Gemini] Model '" << model
                  << "' request failed (transport/SSL error: " << httplib::to_string(gRes.error()) << ")\n";
        return std::nullopt;
    }

    outStatus = gRes->status;
    if (gRes->status == 200) {
        try {
            auto txt = extractGeminiText(gRes->body);
            if (txt.has_value()) return txt;
            std::cerr << "[EventFlow][Gemini] Model '" << model
                      << "' returned 200 but no text part in body: " << gRes->body.substr(0, 500) << "\n";
        } catch (const std::exception& ex) {
            std::cerr << "[EventFlow][Gemini] Model '" << model
                      << "' JSON parse error: " << ex.what() << "\n";
        }
        return std::nullopt;
    }

    std::cerr << "[EventFlow][Gemini] Model '" << model
              << "' failed with HTTP " << gRes->status
              << " | Body: " << gRes->body.substr(0, 500) << "\n";
    return std::nullopt;
}

} // namespace

void registerAIRoutes(httplib::Server& svr, Database& db, const Config& cfg) {
    svr.Post("/api/ai/chat", [&db, &cfg](const httplib::Request& req, httplib::Response& res) {
        auto user = requireAuth(db, req, res);
        if (!user.has_value()) return;

        nlohmann::json body;
        try { body = nlohmann::json::parse(req.body); } catch (...) {
            return sendError(res, 400, "Invalid JSON");
        }

        std::string message = sanitizeText(body.value("message", ""), 1000);
        if (message.empty()) return sendError(res, 400, "Message is required");

        // Gather live SQLite context for the AI
        std::ostringstream ctx;
        ctx << "User: " << user->name << " (Role: " << user->role << ").\n";
        int totalEvents = 0;
        {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement cnt(db.handle(), "SELECT COUNT(*) FROM events WHERE status IN ('PUBLISHED','ONGOING')");
            if (cnt.step()) totalEvents = cnt.colInt(0);

            ctx << "Active/Upcoming Events (" << totalEvents << " total):\n";
            Statement ev(db.handle(),
                "SELECT e.id, e.title, e.category, e.status, e.start_time, v.name, e.max_capacity, "
                "COALESCE((SELECT SUM(quantity_sold) FROM ticket_tiers WHERE event_id = e.id), 0) "
                "FROM events e JOIN venues v ON e.venue_id = v.id "
                "WHERE e.status IN ('PUBLISHED','ONGOING') ORDER BY e.start_time ASC LIMIT 8");
            while (ev.step()) {
                ctx << "- [" << ev.colText(3) << "] " << ev.colText(1)
                    << " (" << ev.colText(2) << ") at " << ev.colText(5)
                    << " on " << ev.colText(4)
                    << " (" << ev.colInt(7) << "/" << ev.colInt(6) << " spots)\n";
            }

            Statement pr(db.handle(),
                "SELECT code, discount_percent FROM promo_codes WHERE is_active = 1 LIMIT 5");
            ctx << "Active Promo Codes: ";
            bool first = true;
            while (pr.step()) {
                if (!first) ctx << ", ";
                ctx << pr.colText(0) << " (" << pr.colInt(1) << "% off)";
                first = false;
            }
            ctx << "\n";
        }

        if (!cfg.gemini_api_key.empty()) {
            std::string prompt =
                "You are EventFlow AI, a concise, helpful assistant inside the EventFlow Event Management SaaS platform.\n"
                "Live platform data:\n" + ctx.str() + "\n"
                "User question: " + message + "\n"
                "Answer accurately based on the live data above in 2-4 concise sentences.";

            nlohmann::json payload = {
                {"contents", {{
                    {"parts", {{{"text", prompt}}}}
                }}}
            };

            std::string primaryModel = cfg.gemini_model.empty() ? "gemini-3.5-flash" : cfg.gemini_model;
            int status = 0;
            auto reply = callGeminiModel(primaryModel, cfg.gemini_api_key, payload, status);

            // Retry once on 503 or 429
            if (!reply.has_value() && (status == 503 || status == 429)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(800));
                reply = callGeminiModel(primaryModel, cfg.gemini_api_key, payload, status);
            }

            // Fall back to gemini-2.5-flash if primary failed with 503/429 (or if primary wasn't already 2.5-flash)
            if (!reply.has_value() && (status == 503 || status == 429 || status == 404) && primaryModel != "gemini-2.5-flash") {
                int fallbackStatus = 0;
                reply = callGeminiModel("gemini-2.5-flash", cfg.gemini_api_key, payload, fallbackStatus);
                if (reply.has_value()) {
                    return sendJson(res, 200, {{"reply", *reply}, {"provider", "gemini"}, {"model", "gemini-2.5-flash"}});
                }
            }

            if (reply.has_value()) {
                return sendJson(res, 200, {{"reply", *reply}, {"provider", "gemini"}, {"model", primaryModel}});
            }
        }

        // Context-aware local SQLite fallback when GEMINI_API_KEY is missing or Gemini API fails
        std::string lower = message;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

        std::ostringstream reply;
        if (lower.find("promo") != std::string::npos || lower.find("discount") != std::string::npos) {
            reply << "Active promo codes currently available in EventFlow: WELCOME20 (20% off), EARLY15 (15% off), STUDENT50 (50% off), and TECH10 (10% off). Apply them during ticket registration!";
        } else if (lower.find("ongoing") != std::string::npos || lower.find("today") != std::string::npos || lower.find("now") != std::string::npos) {
            std::lock_guard<std::mutex> lock(db.mutex());
            Statement s(db.handle(),
                "SELECT e.title, v.name FROM events e JOIN venues v ON e.venue_id = v.id WHERE e.status = 'ONGOING' LIMIT 5");
            reply << "Events happening right now: ";
            bool any = false;
            while (s.step()) {
                if (any) reply << "; ";
                reply << s.colText(0) << " at " << s.colText(1);
                any = true;
            }
            if (!any) reply << "No events are marked ONGOING right now, but there are " << totalEvents << " active/upcoming events.";
        } else {
            reply << "Hi " << user->name << "! There are currently " << totalEvents
                  << " published/ongoing events in EventFlow. You can browse events, check your QR tickets, or use promo code WELCOME20 for 20% off.";
        }

        sendJson(res, 200, {{"reply", reply.str()}, {"provider", "local-assistant"}});
    });
}

} // namespace eventflow
