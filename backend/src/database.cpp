#include "eventflow/database.hpp"
#include <filesystem>
#include <stdexcept>

namespace eventflow {

Database::Database(const std::string& dbPath) {
    std::filesystem::path p(dbPath);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    if (sqlite3_open(dbPath.c_str(), &db_) != SQLITE_OK) {
        std::string err = db_ ? sqlite3_errmsg(db_) : "Unknown SQLite open error";
        if (db_) {
            sqlite3_close(db_);
            db_ = nullptr;
        }
        throw std::runtime_error("Failed to open SQLite database: " + err);
    }

    exec("PRAGMA foreign_keys = ON;");
    exec("PRAGMA journal_mode = WAL;");
    exec("PRAGMA busy_timeout = 5000;");
}

Database::~Database() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void Database::exec(const std::string& sql) {
    char* errMsg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK) {
        std::string err = errMsg ? errMsg : "SQLite exec error";
        if (errMsg) sqlite3_free(errMsg);
        throw std::runtime_error(err);
    }
}

long long Database::lastInsertId() {
    return sqlite3_last_insert_rowid(db_);
}

void Database::initSchema() {
    std::lock_guard<std::mutex> lock(mtx_);

    const char* schemaSql = R"SQL(
        CREATE TABLE IF NOT EXISTS users (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL,
            email TEXT NOT NULL UNIQUE COLLATE NOCASE,
            password_hash TEXT NOT NULL,
            role TEXT NOT NULL CHECK(role IN ('ADMIN','ORGANIZER','ATTENDEE','STAFF')),
            avatar_url TEXT DEFAULT '',
            bio TEXT DEFAULT '',
            phone TEXT DEFAULT '',
            organization TEXT DEFAULT '',
            is_active INTEGER NOT NULL DEFAULT 1,
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            updated_at TEXT NOT NULL DEFAULT (datetime('now'))
        );

        CREATE TABLE IF NOT EXISTS sessions (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER NOT NULL,
            token_hash TEXT NOT NULL UNIQUE,
            expires_at TEXT NOT NULL,
            ip_address TEXT DEFAULT '',
            user_agent TEXT DEFAULT '',
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS venues (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT NOT NULL UNIQUE,
            location TEXT NOT NULL,
            address TEXT DEFAULT '',
            capacity INTEGER NOT NULL CHECK(capacity > 0),
            amenities_json TEXT NOT NULL DEFAULT '[]',
            hourly_rate REAL NOT NULL DEFAULT 0.0,
            description TEXT DEFAULT '',
            image_url TEXT DEFAULT '',
            is_active INTEGER NOT NULL DEFAULT 1,
            created_at TEXT NOT NULL DEFAULT (datetime('now'))
        );

        CREATE TABLE IF NOT EXISTS events (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            title TEXT NOT NULL,
            slug TEXT NOT NULL UNIQUE,
            description TEXT NOT NULL,
            category TEXT NOT NULL,
            status TEXT NOT NULL CHECK(status IN ('DRAFT','PUBLISHED','ONGOING','COMPLETED','CANCELLED')) DEFAULT 'DRAFT',
            organizer_id INTEGER NOT NULL,
            venue_id INTEGER NOT NULL,
            speaker_name TEXT DEFAULT '',
            resources_json TEXT NOT NULL DEFAULT '[]',
            start_time TEXT NOT NULL,
            end_time TEXT NOT NULL,
            max_capacity INTEGER NOT NULL CHECK(max_capacity > 0),
            image_url TEXT DEFAULT '',
            is_featured INTEGER NOT NULL DEFAULT 0,
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            updated_at TEXT NOT NULL DEFAULT (datetime('now')),
            FOREIGN KEY (organizer_id) REFERENCES users(id) ON DELETE CASCADE,
            FOREIGN KEY (venue_id) REFERENCES venues(id) ON DELETE RESTRICT
        );

        CREATE TABLE IF NOT EXISTS ticket_tiers (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            event_id INTEGER NOT NULL,
            name TEXT NOT NULL,
            description TEXT DEFAULT '',
            price REAL NOT NULL CHECK(price >= 0.0),
            quantity_total INTEGER NOT NULL CHECK(quantity_total > 0),
            quantity_sold INTEGER NOT NULL DEFAULT 0 CHECK(quantity_sold >= 0),
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            FOREIGN KEY (event_id) REFERENCES events(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS promo_codes (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            code TEXT NOT NULL UNIQUE COLLATE NOCASE,
            event_id INTEGER,
            discount_percent INTEGER NOT NULL CHECK(discount_percent > 0 AND discount_percent <= 100),
            max_uses INTEGER NOT NULL DEFAULT 100,
            current_uses INTEGER NOT NULL DEFAULT 0,
            expires_at TEXT NOT NULL,
            is_active INTEGER NOT NULL DEFAULT 1,
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            FOREIGN KEY (event_id) REFERENCES events(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS registrations (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            event_id INTEGER NOT NULL,
            user_id INTEGER NOT NULL,
            tier_id INTEGER NOT NULL,
            promo_code_id INTEGER,
            status TEXT NOT NULL CHECK(status IN ('CONFIRMED','CANCELLED')) DEFAULT 'CONFIRMED',
            quantity INTEGER NOT NULL DEFAULT 1 CHECK(quantity > 0),
            unit_price REAL NOT NULL DEFAULT 0.0,
            discount_amount REAL NOT NULL DEFAULT 0.0,
            total_paid REAL NOT NULL DEFAULT 0.0,
            qr_code TEXT NOT NULL UNIQUE,
            registered_at TEXT NOT NULL DEFAULT (datetime('now')),
            cancelled_at TEXT,
            FOREIGN KEY (event_id) REFERENCES events(id) ON DELETE CASCADE,
            FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE,
            FOREIGN KEY (tier_id) REFERENCES ticket_tiers(id) ON DELETE RESTRICT,
            FOREIGN KEY (promo_code_id) REFERENCES promo_codes(id) ON DELETE SET NULL
        );

        CREATE TABLE IF NOT EXISTS waitlist (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            event_id INTEGER NOT NULL,
            user_id INTEGER NOT NULL,
            tier_id INTEGER NOT NULL,
            position INTEGER NOT NULL,
            status TEXT NOT NULL CHECK(status IN ('WAITING','PROMOTED','CANCELLED')) DEFAULT 'WAITING',
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            promoted_at TEXT,
            FOREIGN KEY (event_id) REFERENCES events(id) ON DELETE CASCADE,
            FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE,
            FOREIGN KEY (tier_id) REFERENCES ticket_tiers(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS checkins (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            registration_id INTEGER NOT NULL UNIQUE,
            event_id INTEGER NOT NULL,
            user_id INTEGER NOT NULL,
            staff_id INTEGER NOT NULL,
            method TEXT NOT NULL CHECK(method IN ('QR','MANUAL')) DEFAULT 'QR',
            checked_in_at TEXT NOT NULL DEFAULT (datetime('now')),
            FOREIGN KEY (registration_id) REFERENCES registrations(id) ON DELETE CASCADE,
            FOREIGN KEY (event_id) REFERENCES events(id) ON DELETE CASCADE,
            FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE,
            FOREIGN KEY (staff_id) REFERENCES users(id) ON DELETE RESTRICT
        );

        CREATE TABLE IF NOT EXISTS notifications (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER NOT NULL,
            title TEXT NOT NULL,
            message TEXT NOT NULL,
            type TEXT NOT NULL CHECK(type IN ('INFO','SUCCESS','WARNING','PROMOTION')) DEFAULT 'INFO',
            is_read INTEGER NOT NULL DEFAULT 0,
            link TEXT DEFAULT '',
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
        );

        CREATE TABLE IF NOT EXISTS audit_log (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER,
            user_email TEXT DEFAULT '',
            action TEXT NOT NULL,
            entity_type TEXT NOT NULL,
            entity_id INTEGER DEFAULT 0,
            details_json TEXT DEFAULT '{}',
            ip_address TEXT DEFAULT '',
            created_at TEXT NOT NULL DEFAULT (datetime('now')),
            FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE SET NULL
        );

        CREATE INDEX IF NOT EXISTS idx_sessions_token ON sessions(token_hash);
        CREATE INDEX IF NOT EXISTS idx_sessions_user ON sessions(user_id);
        CREATE INDEX IF NOT EXISTS idx_events_status ON events(status);
        CREATE INDEX IF NOT EXISTS idx_events_venue_time ON events(venue_id, start_time, end_time);
        CREATE INDEX IF NOT EXISTS idx_events_organizer ON events(organizer_id);
        CREATE INDEX IF NOT EXISTS idx_ticket_tiers_event ON ticket_tiers(event_id);
        CREATE INDEX IF NOT EXISTS idx_registrations_event ON registrations(event_id);
        CREATE INDEX IF NOT EXISTS idx_registrations_user ON registrations(user_id);
        CREATE INDEX IF NOT EXISTS idx_registrations_qr ON registrations(qr_code);
        CREATE INDEX IF NOT EXISTS idx_waitlist_event_status ON waitlist(event_id, status, position);
        CREATE INDEX IF NOT EXISTS idx_checkins_event ON checkins(event_id);
        CREATE INDEX IF NOT EXISTS idx_notifications_user ON notifications(user_id, is_read);
        CREATE INDEX IF NOT EXISTS idx_audit_log_created ON audit_log(created_at DESC);
    )SQL";

    exec(schemaSql);
}

} // namespace eventflow
