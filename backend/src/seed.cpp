#include "eventflow/seed.hpp"
#include "eventflow/auth.hpp"
#include "json.hpp"
#include <ctime>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace eventflow {

namespace {

std::string offsetDateTime(int daysOffset, int hourUtc, int durationHours = 0) {
    std::time_t now = std::time(nullptr);
    std::tm tmUtc{};
#ifdef _WIN32
    gmtime_s(&tmUtc, &now);
#else
    gmtime_r(&now, &tmUtc);
#endif
    tmUtc.tm_hour = hourUtc;
    tmUtc.tm_min = 0;
    tmUtc.tm_sec = 0;
    std::time_t base = std::mktime(&tmUtc);
    base += static_cast<std::time_t>(daysOffset) * 86400 + static_cast<std::time_t>(durationHours) * 3600;
    std::tm out{};
#ifdef _WIN32
    gmtime_s(&out, &base);
#else
    gmtime_r(&base, &out);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:00", &out);
    return std::string(buf);
}

std::string offsetHoursNow(int hoursOffset) {
    std::time_t t = std::time(nullptr) + static_cast<std::time_t>(hoursOffset) * 3600;
    std::tm out{};
#ifdef _WIN32
    gmtime_s(&out, &t);
#else
    gmtime_r(&t, &out);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:00", &out);
    return std::string(buf);
}

} // namespace

void seedDemoData(Database& db, const Config& cfg) {
    std::lock_guard<std::mutex> lock(db.mutex());

    {
        Statement check(db.handle(), "SELECT COUNT(*) FROM users");
        if (check.step() && check.colInt(0) > 0) {
            return; // Idempotent: already seeded
        }
    }

    if (!cfg.demo_mode) {
        if (!cfg.admin_email.empty() && !cfg.admin_password.empty()) {
            Statement s(db.handle(),
                "INSERT INTO users (name, email, password_hash, role, organization, bio) VALUES (?, ?, ?, 'ADMIN', 'EventFlow', 'Platform Administrator')");
            s.bindText(1, "Platform Admin");
            s.bindText(2, cfg.admin_email);
            s.bindText(3, hashPassword(cfg.admin_password));
            s.step();
        }
        return;
    }

    db.exec("BEGIN TRANSACTION;");
    try {
        std::string demoHash = hashPassword("Demo@12345");
        std::string adminEmail = !cfg.admin_email.empty() ? cfg.admin_email : "admin@eventflow.demo";
        std::string adminHash = !cfg.admin_password.empty() ? hashPassword(cfg.admin_password) : demoHash;

        struct SeedUser {
            std::string name, email, pwHash, role, org, bio, phone;
        };
        std::vector<SeedUser> users = {
            {"Elena Vance", adminEmail, adminHash, "ADMIN", "EventFlow Inc.", "Platform Administrator & Operations Lead", "+1 (415) 555-0101"},
            {"Marcus Sterling", "organizer@eventflow.demo", demoHash, "ORGANIZER", "Horizon Conferences", "Senior Event Producer & Program Director", "+1 (415) 555-0102"},
            {"Maya Lin", "attendee@eventflow.demo", demoHash, "ATTENDEE", "Northstar Labs", "Product Designer & Tech Enthusiast", "+1 (415) 555-0103"},
            {"Jordan Brooks", "staff@eventflow.demo", demoHash, "STAFF", "EventFlow Operations", "Lead Check-in & Venue Coordinator", "+1 (415) 555-0104"},
            {"Liam Chen", "liam.chen@example.com", demoHash, "ATTENDEE", "CloudScale AI", "ML Systems Engineer", "+1 (415) 555-0105"},
            {"Sophia Patel", "sophia.patel@example.com", demoHash, "ATTENDEE", "Vanguard Studio", "Creative Director", "+1 (415) 555-0106"},
            {"Noah Williams", "noah.w@example.com", demoHash, "ATTENDEE", "FinTech Collective", "VP of Strategy", "+1 (415) 555-0107"},
            {"Clara Moreau", "clara.m@example.com", demoHash, "ORGANIZER", "Atelier Summit", "Design & Culture Curator", "+1 (415) 555-0108"}
        };

        std::vector<long long> userIds;
        for (const auto& u : users) {
            Statement s(db.handle(),
                "INSERT INTO users (name, email, password_hash, role, organization, bio, phone) VALUES (?, ?, ?, ?, ?, ?, ?)");
            s.bindText(1, u.name);
            s.bindText(2, u.email);
            s.bindText(3, u.pwHash);
            s.bindText(4, u.role);
            s.bindText(5, u.org);
            s.bindText(6, u.bio);
            s.bindText(7, u.phone);
            s.step();
            userIds.push_back(db.lastInsertId());
        }
        // userIds: 0=admin, 1=organizer, 2=attendee, 3=staff, 4..6=attendees, 7=organizer2

        struct SeedVenue {
            std::string name, location, address, desc, img;
            int capacity;
            double rate;
            std::vector<std::string> amenities;
        };
        std::vector<SeedVenue> venues = {
            {"Innovation Lab", "Floor 2, West Wing", "450 Mission St, San Francisco, CA", "Intimate workshop studio with modular seating and dual 4K displays.", "/images/events/workshop.svg", 40, 250.0, {"Projector 4K", "Whiteboards", "High-Speed WiFi", "Coffee Bar"}},
            {"Summit Studio", "Downtown Arts District", "210 Howard St, San Francisco, CA", "Modern mid-size auditorium ideal for product launches and panels.", "/images/events/design.svg", 120, 550.0, {"Stage Lighting", "Audio Rig", "Live Stream Kit", "Green Room"}},
            {"Skyline Rooftop", "Penthouse Terrace", "88 Pine St, San Francisco, CA", "Open-air glass pavilion overlooking the bay for executive mixers.", "/images/events/networking.svg", 180, 800.0, {"Audio Rig", "Catering Prep", "Outdoor Heaters", "Bar Service"}},
            {"Harbor Pavilion", "Waterfront Pier 27", "Pier 27 Embarcadero, San Francisco, CA", "Spacious waterfront hall with exhibition booths and main stage.", "/images/events/business.svg", 300, 1200.0, {"Projector 4K", "Live Stream Kit", "Exhibition Booths", "VIP Lounge"}},
            {"Grand Meridian Hall", "Civic Center Plaza", "750 Market St, San Francisco, CA", "Flagship conference ballroom with tiered seating and simultaneous translation.", "/images/events/tech.svg", 650, 2400.0, {"Dual 4K Screens", "Audio Rig", "Live Stream Kit", "Press Room"}},
            {"Civic Auditorium", "Metro Convention Campus", "99 Grove St, San Francisco, CA", "Full-scale keynote arena for major summits and concerts.", "/images/events/music.svg", 1000, 4200.0, {"Concert Sound", "Stage Lighting", "Backstage Suites", "Broadcast Rig"}}
        };

        std::vector<long long> venueIds;
        for (const auto& v : venues) {
            Statement s(db.handle(),
                "INSERT INTO venues (name, location, address, capacity, amenities_json, hourly_rate, description, image_url) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
            s.bindText(1, v.name);
            s.bindText(2, v.location);
            s.bindText(3, v.address);
            s.bindInt(4, v.capacity);
            s.bindText(5, nlohmann::json(v.amenities).dump());
            s.bindDouble(6, v.rate);
            s.bindText(7, v.desc);
            s.bindText(8, v.img);
            s.step();
            venueIds.push_back(db.lastInsertId());
        }

        struct SeedEvent {
            std::string title, slug, desc, category, status, speaker, start, end, img;
            int orgIdx, venueIdx, maxCap, featured;
            std::vector<std::string> resources;
            double basePrice;
        };

        std::vector<SeedEvent> events = {
            // Ongoing (happening right now)
            {"AI Systems Summit 2026", "ai-systems-summit-2026", "Deep dive into production LLM infrastructure, distributed inference, and agentic architectures.", "Technology", "ONGOING", "Dr. Aris Thorne", offsetHoursNow(-2), offsetHoursNow(5), "/images/events/tech.svg", 1, 4, 500, 1, {"Live Stream Kit", "Audio Rig"}, 199.0},
            {"Design Leadership Forum", "design-leadership-forum", "Interactive sessions for design VPs and staff product designers scaling design systems.", "Design", "ONGOING", "Camille Laurent", offsetHoursNow(-1), offsetHoursNow(4), "/images/events/design.svg", 7, 1, 110, 1, {"Stage Lighting"}, 149.0},

            // Upcoming Published Events (next 2 to 40 days)
            {"AI Engineering Bootcamp", "ai-engineering-bootcamp", "Hands-on intensive building RAG pipelines, evaluation harnesses, and C++ inference runtimes. Limited to 20 seats.", "Workshop", "PUBLISHED", "Devon Brooks", offsetDateTime(3, 9), offsetDateTime(3, 17), "/images/events/workshop.svg", 1, 0, 20, 1, {"Projector 4K"}, 299.0},
            {"Global FinTech & Payments Expo", "global-fintech-expo", "Connecting institutional banking leaders, stablecoin architects, and compliance pioneers.", "Business", "PUBLISHED", "Elena Rostova", offsetDateTime(5, 10), offsetDateTime(5, 18), "/images/events/business.svg", 1, 4, 600, 1, {"Live Stream Kit"}, 249.0},
            {"Cloud Native & Kubernetes Day", "cloud-native-k8s-day", "Practical talks on eBPF observability, zero-trust service meshes, and multi-cluster resilience.", "Technology", "PUBLISHED", "Kenji Takahashi", offsetDateTime(7, 9), offsetDateTime(7, 17), "/images/events/tech.svg", 1, 3, 280, 0, {"Projector 4K"}, 129.0},
            {"Founder & VC Rooftop Mixer", "founder-vc-rooftop-mixer", "Curated evening networking for seed-stage founders and institutional investors.", "Networking", "PUBLISHED", "Marcus Sterling", offsetDateTime(9, 18), offsetDateTime(9, 22), "/images/events/networking.svg", 1, 2, 150, 0, {"Audio Rig"}, 75.0},
            {"Quantum Computing Symposium", "quantum-computing-symposium", "Latest breakthroughs in topological qubits, error correction, and quantum chemistry simulations.", "Science", "PUBLISHED", "Prof. Hannah Vance", offsetDateTime(11, 9), offsetDateTime(11, 17), "/images/events/science.svg", 7, 3, 250, 1, {"Projector 4K"}, 180.0},
            {"Modern C++ & Systems Craft", "modern-cpp-systems-craft", "High-performance networking, lock-free concurrency, and C++20/23 in financial and game engines.", "Technology", "PUBLISHED", "Bjarne Lindqvist", offsetDateTime(13, 10), offsetDateTime(13, 18), "/images/events/tech.svg", 1, 1, 120, 0, {"Live Stream Kit"}, 159.0},
            {"Indie Synth & Visual Arts Night", "indie-synth-visual-arts", "Live modular synthesizer performances paired with generative projection mapping.", "Music & Arts", "PUBLISHED", "Aria Solis", offsetDateTime(15, 19), offsetDateTime(15, 23), "/images/events/music.svg", 7, 5, 850, 1, {"Concert Sound", "Stage Lighting"}, 65.0},
            {"Product Analytics Masterclass", "product-analytics-masterclass", "Cohort retention modeling, experimentation frameworks, and instrumentation best practices.", "Workshop", "PUBLISHED", "Rachel Kim", offsetDateTime(17, 13), offsetDateTime(17, 17), "/images/events/workshop.svg", 1, 0, 40, 0, {"Projector 4K"}, 95.0},
            {"Sustainable Urban Architecture", "sustainable-urban-architecture", "Mass timber, net-zero campuses, and adaptive reuse case studies from global studios.", "Design", "PUBLISHED", "Mateo Silva", offsetDateTime(19, 10), offsetDateTime(19, 16), "/images/events/design.svg", 7, 3, 280, 0, {"Projector 4K"}, 110.0},
            {"Biotech & Longevity Frontier", "biotech-longevity-frontier", "Exploring CRISPR therapeutics, protein folding models, and clinical trial automation.", "Science", "PUBLISHED", "Dr. Nadia Okafor", offsetDateTime(21, 9), offsetDateTime(21, 17), "/images/events/science.svg", 1, 4, 500, 0, {"Live Stream Kit"}, 220.0},
            {"B2B SaaS Growth Summit", "b2b-saas-growth-summit", "Playbooks for enterprise outbound, product-led growth, and net-dollar retention.", "Business", "PUBLISHED", "Lucas Meyer", offsetDateTime(24, 9), offsetDateTime(24, 17), "/images/events/business.svg", 1, 3, 300, 0, {"Audio Rig"}, 175.0},
            {"Cybersecurity Red Team Lab", "cybersecurity-red-team-lab", "Hands-on offensive security workshop covering API hardening and cloud IAM auditing.", "Workshop", "PUBLISHED", "Zoe Winters", offsetDateTime(27, 10), offsetDateTime(27, 16), "/images/events/workshop.svg", 1, 0, 35, 0, {"Projector 4K"}, 140.0},
            {"Symphonic Film Score Gala", "symphonic-film-score-gala", "60-piece orchestra performing iconic sci-fi and contemporary cinema scores.", "Music & Arts", "PUBLISHED", "Maestro Julian Ross", offsetDateTime(30, 19), offsetDateTime(30, 22), "/images/events/music.svg", 7, 5, 950, 1, {"Concert Sound"}, 120.0},
            {"Women in Tech Leadership", "women-in-tech-leadership", "Keynotes, mentorship circles, and executive panels advancing engineering leadership.", "Networking", "PUBLISHED", "Priya Sharma", offsetDateTime(33, 14), offsetDateTime(33, 19), "/images/events/networking.svg", 7, 2, 160, 0, {"Audio Rig"}, 55.0},

            // Draft & Cancelled Events
            {"Edge Robotics Hackathon (Draft)", "edge-robotics-hackathon", "48-hour hardware and embedded vision sprint for autonomous drones.", "Technology", "DRAFT", "Samir Patel", offsetDateTime(42, 9), offsetDateTime(42, 18), "/images/events/tech.svg", 1, 1, 100, 0, {}, 45.0},
            {"Winter Crypto Policy Roundtable", "winter-crypto-policy", "Cancelled due to speaker travel reschedule. Refunds issued automatically.", "Business", "CANCELLED", "Arthur Pendelton", offsetDateTime(10, 14), offsetDateTime(10, 17), "/images/events/business.svg", 1, 2, 120, 0, {}, 90.0},

            // Past Completed Events (for rich historical analytics & past registrations)
            {"DevOps Velocity Conference", "devops-velocity-conf", "CI/CD pipelines, platform engineering, and incident response postmortems.", "Technology", "COMPLETED", "Tariq Al-Mansoor", offsetDateTime(-28, 9), offsetDateTime(-28, 17), "/images/events/tech.svg", 1, 4, 550, 0, {"Live Stream Kit"}, 189.0},
            {"Brand Identity & Typography", "brand-identity-typography", "Craft of custom typefaces, editorial grids, and visual storytelling.", "Design", "COMPLETED", "Freya Lindholm", offsetDateTime(-22, 10), offsetDateTime(-22, 16), "/images/events/design.svg", 7, 1, 115, 0, {"Stage Lighting"}, 115.0},
            {"Climate Tech Investors Day", "climate-tech-investors-day", "Grid storage, green hydrogen, and carbon accounting startups pitching Series A funds.", "Business", "COMPLETED", "Oliver Grant", offsetDateTime(-16, 9), offsetDateTime(-16, 17), "/images/events/business.svg", 1, 3, 280, 0, {"Projector 4K"}, 210.0},
            {"Genomics Data Workshop", "genomics-data-workshop", "Analyzing single-cell RNA-seq datasets using open-source Python and C++ tools.", "Science", "COMPLETED", "Dr. Mei Zhou", offsetDateTime(-12, 10), offsetDateTime(-12, 16), "/images/events/science.svg", 7, 0, 38, 0, {"Projector 4K"}, 85.0},
            {"Autumn Jazz & Rooftop Sessions", "autumn-jazz-rooftop", "Quartet performances with craft mocktails and panoramic city views.", "Music & Arts", "COMPLETED", "Miles Donovan", offsetDateTime(-7, 18), offsetDateTime(-7, 22), "/images/events/music.svg", 7, 2, 170, 0, {"Audio Rig"}, 60.0},
            {"Bay Area Product Builders", "bay-area-product-builders", "Lightning demos and peer feedback for early-stage SaaS builders.", "Networking", "COMPLETED", "Nina Alvarez", offsetDateTime(-3, 17), offsetDateTime(-3, 21), "/images/events/networking.svg", 1, 1, 100, 0, {"Audio Rig"}, 35.0}
        };

        std::vector<long long> eventIds;
        std::vector<std::vector<long long>> eventTierIds;

        for (size_t i = 0; i < events.size(); ++i) {
            const auto& e = events[i];
            Statement s(db.handle(),
                "INSERT INTO events (title, slug, description, category, status, organizer_id, venue_id, "
                "speaker_name, resources_json, start_time, end_time, max_capacity, image_url, is_featured) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
            s.bindText(1, e.title);
            s.bindText(2, e.slug);
            s.bindText(3, e.desc);
            s.bindText(4, e.category);
            s.bindText(5, e.status);
            s.bindInt64(6, userIds[e.orgIdx]);
            s.bindInt64(7, venueIds[e.venueIdx]);
            s.bindText(8, e.speaker);
            s.bindText(9, nlohmann::json(e.resources).dump());
            s.bindText(10, e.start);
            s.bindText(11, e.end);
            s.bindInt(12, e.maxCap);
            s.bindText(13, e.img);
            s.bindInt(14, e.featured);
            s.step();
            long long eid = db.lastInsertId();
            eventIds.push_back(eid);

            // Create 2-3 ticket tiers per event
            std::vector<long long> tierIds;
            if (i == 2) {
                // AI Engineering Bootcamp: exact capacity 20 so we can fill it to 20/20 for waitlist demo
                Statement t1(db.handle(),
                    "INSERT INTO ticket_tiers (event_id, name, description, price, quantity_total, quantity_sold) VALUES (?, ?, ?, ?, ?, 0)");
                t1.bindInt64(1, eid);
                t1.bindText(2, "Standard Seat");
                t1.bindText(3, "Full-day hands-on lab access & lunch");
                t1.bindDouble(4, e.basePrice);
                t1.bindInt(5, 20);
                t1.step();
                tierIds.push_back(db.lastInsertId());
            } else {
                int earlyCap = std::max(5, e.maxCap / 4);
                int stdCap = std::max(10, e.maxCap / 2);
                int vipCap = std::max(5, e.maxCap - earlyCap - stdCap);

                struct TierDef { std::string name, desc; double mult; int cap; };
                std::vector<TierDef> tdefs = {
                    {"Early Bird", "Limited discounted advance pass", 0.75, earlyCap},
                    {"Standard", "General admission & session access", 1.0, stdCap},
                    {"VIP Pass", "Front-row seating, speaker dinner & lounge", 1.75, vipCap}
                };
                for (const auto& td : tdefs) {
                    Statement t(db.handle(),
                        "INSERT INTO ticket_tiers (event_id, name, description, price, quantity_total, quantity_sold) VALUES (?, ?, ?, ?, ?, 0)");
                    t.bindInt64(1, eid);
                    t.bindText(2, td.name);
                    t.bindText(3, td.desc);
                    t.bindDouble(4, std::round(e.basePrice * td.mult));
                    t.bindInt(5, td.cap);
                    t.step();
                    tierIds.push_back(db.lastInsertId());
                }
            }
            eventTierIds.push_back(tierIds);
        }

        // Promo codes
        struct SeedPromo { std::string code; int discount; int maxUses; std::string exp; int active; };
        std::vector<SeedPromo> promos = {
            {"WELCOME20", 20, 200, offsetDateTime(90, 23), 1},
            {"EARLY15", 15, 150, offsetDateTime(60, 23), 1},
            {"STUDENT50", 50, 100, offsetDateTime(120, 23), 1},
            {"VIP25", 25, 50, offsetDateTime(45, 23), 1},
            {"TECH10", 10, 300, offsetDateTime(90, 23), 1},
            {"EXPIRED10", 10, 50, offsetDateTime(-5, 23), 0}
        };
        std::vector<long long> promoIds;
        for (const auto& p : promos) {
            Statement s(db.handle(),
                "INSERT INTO promo_codes (code, event_id, discount_percent, max_uses, current_uses, expires_at, is_active) "
                "VALUES (?, NULL, ?, ?, 0, ?, ?)");
            s.bindText(1, p.code);
            s.bindInt(2, p.discount);
            s.bindInt(3, p.maxUses);
            s.bindText(4, p.exp);
            s.bindInt(5, p.active);
            s.step();
            promoIds.push_back(db.lastInsertId());
        }

        // Helper to insert a registration and update tier sold count
        auto addReg = [&](size_t evIdx, size_t tierIdx, size_t uIdx, const std::string& qrSuffix,
                          bool checkedIn, const std::string& method, int daysAgo) -> long long {
            long long eid = eventIds[evIdx];
            long long tid = eventTierIds[evIdx][tierIdx];
            long long uid = userIds[uIdx];

            double unitPrice = 0.0;
            {
                Statement q(db.handle(), "SELECT price FROM ticket_tiers WHERE id = ?");
                q.bindInt64(1, tid);
                if (q.step()) unitPrice = q.colDouble(0);
            }

            std::string qr = "EF-" + std::to_string(eid) + "-" + qrSuffix;
            std::string regAt = offsetDateTime(-daysAgo, 12);

            Statement ins(db.handle(),
                "INSERT INTO registrations (event_id, user_id, tier_id, status, quantity, unit_price, discount_amount, total_paid, qr_code, registered_at) "
                "VALUES (?, ?, ?, 'CONFIRMED', 1, ?, 0.0, ?, ?, ?)");
            ins.bindInt64(1, eid);
            ins.bindInt64(2, uid);
            ins.bindInt64(3, tid);
            ins.bindDouble(4, unitPrice);
            ins.bindDouble(5, unitPrice);
            ins.bindText(6, qr);
            ins.bindText(7, regAt);
            ins.step();
            long long regId = db.lastInsertId();

            Statement upd(db.handle(), "UPDATE ticket_tiers SET quantity_sold = quantity_sold + 1 WHERE id = ?");
            upd.bindInt64(1, tid);
            upd.step();

            if (checkedIn) {
                Statement ci(db.handle(),
                    "INSERT INTO checkins (registration_id, event_id, user_id, staff_id, method, checked_in_at) "
                    "VALUES (?, ?, ?, ?, ?, ?)");
                ci.bindInt64(1, regId);
                ci.bindInt64(2, eid);
                ci.bindInt64(3, uid);
                ci.bindInt64(4, userIds[3]); // staff
                ci.bindText(5, method);
                ci.bindText(6, offsetDateTime(-daysAgo + 1, 9));
                ci.step();
            }
            return regId;
        };

        int seq = 1000;
        auto nextSuffix = [&]() { return "DEMO" + std::to_string(++seq); };

        // 1. Fill AI Engineering Bootcamp (event index 2, capacity 20) to 20/20!
        // Include attendee@eventflow.demo (idx 2) so they can test cancelling or viewing ticket
        addReg(2, 0, 2, nextSuffix(), false, "QR", 4);
        for (int k = 0; k < 19; ++k) {
            size_t u = 4 + (k % 3); // users 4, 5, 6
            addReg(2, 0, u, nextSuffix(), false, "QR", 5 + (k % 4));
        }

        // Waitlist entries for AI Engineering Bootcamp (event index 2)
        for (int w = 0; w < 3; ++w) {
            Statement wl(db.handle(),
                "INSERT INTO waitlist (event_id, user_id, tier_id, position, status) VALUES (?, ?, ?, ?, 'WAITING')");
            wl.bindInt64(1, eventIds[2]);
            wl.bindInt64(2, userIds[4 + w]);
            wl.bindInt64(3, eventTierIds[2][0]);
            wl.bindInt(4, w + 1);
            wl.step();
        }

        // 2. Ongoing events (indices 0, 1) - mix of checked-in and pending check-in
        addReg(0, 1, 2, nextSuffix(), false, "QR", 6); // attendee has ticket for ongoing AI Systems Summit (ready for QR check-in!)
        addReg(0, 2, 4, nextSuffix(), true, "QR", 10);
        addReg(0, 0, 5, nextSuffix(), true, "MANUAL", 12);
        addReg(0, 1, 6, nextSuffix(), false, "QR", 8);
        addReg(1, 1, 2, nextSuffix(), true, "QR", 7);
        addReg(1, 0, 5, nextSuffix(), true, "QR", 9);

        // 3. Upcoming events (indices 3..15)
        addReg(3, 1, 2, nextSuffix(), false, "QR", 3);
        addReg(3, 2, 4, nextSuffix(), false, "QR", 4);
        addReg(3, 0, 5, nextSuffix(), false, "QR", 6);
        addReg(4, 0, 2, nextSuffix(), false, "QR", 2);
        addReg(4, 1, 6, nextSuffix(), false, "QR", 5);
        addReg(5, 1, 4, nextSuffix(), false, "QR", 2);
        addReg(6, 2, 5, nextSuffix(), false, "QR", 3);
        addReg(7, 1, 4, nextSuffix(), false, "QR", 1);
        addReg(8, 0, 2, nextSuffix(), false, "QR", 2);
        addReg(8, 1, 6, nextSuffix(), false, "QR", 3);
        addReg(9, 1, 5, nextSuffix(), false, "QR", 1);
        addReg(11, 2, 6, nextSuffix(), false, "QR", 2);
        addReg(12, 1, 4, nextSuffix(), false, "QR", 4);
        addReg(14, 2, 5, nextSuffix(), false, "QR", 3);

        // 4. Past completed events (indices 18..23) with high check-in rates for realistic analytics
        std::vector<size_t> pastIndices = {18, 19, 20, 21, 22, 23};
        for (size_t evIdx : pastIndices) {
            addReg(evIdx, 0, 2, nextSuffix(), true, "QR", 20);
            addReg(evIdx, 1, 4, nextSuffix(), true, "QR", 21);
            addReg(evIdx, 2, 5, nextSuffix(), true, "MANUAL", 22);
            addReg(evIdx, 1, 6, nextSuffix(), (evIdx % 2 == 0), "QR", 23);
        }

        // Notifications for demo accounts
        struct SeedNotif { size_t uIdx; std::string title, msg, type, link; };
        std::vector<SeedNotif> notifs = {
            {0, "System Health Optimal", "All 24 events and 6 venues are synchronized. Automated database backup ready.", "INFO", "/analytics"},
            {0, "High Waitlist Demand", "AI Engineering Bootcamp has reached 100% capacity with 3 attendees on the waitlist.", "WARNING", "/events/3"},
            {1, "AI Systems Summit Live", "Your event AI Systems Summit 2026 is currently ongoing with active check-ins.", "SUCCESS", "/organizer"},
            {1, "Schedule Advisory", "2 upcoming events next week at Harbor Pavilion. Verify AV resources.", "INFO", "/calendar"},
            {2, "Your QR Ticket is Ready", "AI Systems Summit 2026 is happening today! Present your QR pass at Grand Meridian Hall.", "SUCCESS", "/tickets"},
            {2, "Recommended for You", "Based on your interest in Design & Tech, check out Modern C++ & Systems Craft.", "INFO", "/recommendations"},
            {3, "Check-in Desk Open", "AI Systems Summit 2026 and Design Leadership Forum are active for QR & manual check-in.", "INFO", "/checkin"}
        };
        for (const auto& n : notifs) {
            Statement s(db.handle(),
                "INSERT INTO notifications (user_id, title, message, type, link) VALUES (?, ?, ?, ?, ?)");
            s.bindInt64(1, userIds[n.uIdx]);
            s.bindText(2, n.title);
            s.bindText(3, n.msg);
            s.bindText(4, n.type);
            s.bindText(5, n.link);
            s.step();
        }

        // Audit logs
        struct SeedAudit { size_t uIdx; std::string email, action, entity; long long eid; std::string details; };
        std::vector<SeedAudit> audits = {
            {0, adminEmail, "SYSTEM_SEED", "system", 0, R"({"message":"Initial demo dataset seeded"})"},
            {1, "organizer@eventflow.demo", "EVENT_PUBLISHED", "event", eventIds[0], R"({"title":"AI Systems Summit 2026"})"},
            {1, "organizer@eventflow.demo", "EVENT_CANCELLED", "event", eventIds[17], R"({"reason":"Speaker travel reschedule"})"},
            {3, "staff@eventflow.demo", "CHECKIN_COMPLETED", "checkin", 1, R"({"method":"QR","event":"AI Systems Summit 2026"})"},
            {0, adminEmail, "VENUE_VERIFIED", "venue", venueIds[4], R"({"capacity":650})"}
        };
        for (const auto& a : audits) {
            Statement s(db.handle(),
                "INSERT INTO audit_log (user_id, user_email, action, entity_type, entity_id, details_json, ip_address) "
                "VALUES (?, ?, ?, ?, ?, ?, '127.0.0.1')");
            s.bindInt64(1, userIds[a.uIdx]);
            s.bindText(2, a.email);
            s.bindText(3, a.action);
            s.bindText(4, a.entity);
            s.bindInt64(5, a.eid);
            s.bindText(6, a.details);
            s.step();
        }

        db.exec("COMMIT;");
    } catch (...) {
        db.exec("ROLLBACK;");
        throw;
    }
}

void resetAdminCredentials(Database& db, const Config& cfg) {
    std::string adminEmail = !cfg.admin_email.empty() ? cfg.admin_email : "admin@eventflow.demo";
    std::string adminPw = !cfg.admin_password.empty() ? cfg.admin_password : "Demo@12345";
    std::string pwHash = hashPassword(adminPw);

    std::lock_guard<std::mutex> lock(db.mutex());
    Statement q(db.handle(), "SELECT id FROM users WHERE role = 'ADMIN' ORDER BY id ASC LIMIT 1");
    if (q.step()) {
        long long adminId = q.colInt64(0);
        Statement u(db.handle(),
            "UPDATE users SET email = ?, password_hash = ?, is_active = 1, updated_at = datetime('now') WHERE id = ?");
        u.bindText(1, adminEmail);
        u.bindText(2, pwHash);
        u.bindInt64(3, adminId);
        u.step();

        Statement del(db.handle(), "DELETE FROM sessions WHERE user_id = ?");
        del.bindInt64(1, adminId);
        del.step();
    } else {
        Statement ins(db.handle(),
            "INSERT INTO users (name, email, password_hash, role, organization, bio) "
            "VALUES ('Elena Vance', ?, ?, 'ADMIN', 'EventFlow Inc.', 'Platform Administrator')");
        ins.bindText(1, adminEmail);
        ins.bindText(2, pwHash);
        ins.step();
    }
}

} // namespace eventflow
