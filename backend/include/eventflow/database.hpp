#pragma once
#include <sqlite3.h>
#include <mutex>
#include <stdexcept>
#include <string>

namespace eventflow {

class Statement {
public:
    Statement(sqlite3* db, const std::string& sql) : db_(db), stmt_(nullptr) {
        if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("SQLite prepare error: ") + sqlite3_errmsg(db_));
        }
    }
    ~Statement() {
        if (stmt_) sqlite3_finalize(stmt_);
    }
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    void bindText(int idx, const std::string& val) {
        sqlite3_bind_text(stmt_, idx, val.c_str(), static_cast<int>(val.size()), SQLITE_TRANSIENT);
    }
    void bindInt(int idx, int val) { sqlite3_bind_int(stmt_, idx, val); }
    void bindInt64(int idx, long long val) { sqlite3_bind_int64(stmt_, idx, val); }
    void bindDouble(int idx, double val) { sqlite3_bind_double(stmt_, idx, val); }
    void bindNull(int idx) { sqlite3_bind_null(stmt_, idx); }

    bool step() {
        int rc = sqlite3_step(stmt_);
        if (rc == SQLITE_ROW) return true;
        if (rc == SQLITE_DONE) return false;
        throw std::runtime_error(std::string("SQLite step error: ") + sqlite3_errmsg(db_));
    }

    int colInt(int col) const { return sqlite3_column_int(stmt_, col); }
    long long colInt64(int col) const { return sqlite3_column_int64(stmt_, col); }
    double colDouble(int col) const { return sqlite3_column_double(stmt_, col); }
    bool isNull(int col) const { return sqlite3_column_type(stmt_, col) == SQLITE_NULL; }
    std::string colText(int col) const {
        const unsigned char* txt = sqlite3_column_text(stmt_, col);
        return txt ? reinterpret_cast<const char*>(txt) : "";
    }

private:
    sqlite3* db_;
    sqlite3_stmt* stmt_;
};

class Database {
public:
    explicit Database(const std::string& dbPath);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void initSchema();
    void exec(const std::string& sql);
    long long lastInsertId();

    sqlite3* handle() { return db_; }
    std::mutex& mutex() { return mtx_; }

private:
    sqlite3* db_ = nullptr;
    std::mutex mtx_;
};

} // namespace eventflow
