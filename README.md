# EventFlow — Enterprise Event Management System

EventFlow is a full-stack, deployable Event Management SaaS built with a **C++17** backend (`cpp-httplib`, `nlohmann/json`, `SQLite3`, `OpenSSL`), a **React + TypeScript + Tailwind CSS + Chart.js** frontend, automatic SQLite schema initialization, and single-container **Docker / Render** deployment.

## Repository Structure

```text
eventflow/
├── backend/
│   ├── include/
│   │   ├── httplib.h                # cpp-httplib v0.18.3 (with OpenSSL support)
│   │   ├── json.hpp                 # nlohmann/json v3.11.3
│   │   └── eventflow/               # config, database, auth, seed, routes headers
│   └── src/
│       ├── main.cpp                 # HTTP server, static SPA serving, DB init
│       ├── database.cpp             # SQLite3 RAII, WAL mode, 11-table schema
│       ├── auth.cpp                 # PBKDF2-HMAC-SHA256, sessions, rate limiting, audit
│       ├── seed.cpp                 # Idempotent demo & admin seeder
│       ├── routes_auth.cpp          # Auth, profile, notifications endpoints
│       ├── routes_events.cpp        # Events, lifecycle, conflict detection, venues, recs
│       ├── routes_registrations.cpp # Registrations, promos, waitlist promotion, check-in
│       ├── routes_admin.cpp         # Analytics, user management, audit logs, promos
│       └── routes_ai.cpp            # Gemini AI integration + live SQLite fallback
├── frontend/
│   ├── public/images/events/        # Local SVG event cover illustrations
│   └── src/
│       ├── components/              # Layout, EventCard, StatCard, StatusBadge, ConfirmDialog
│       ├── context/                 # AuthContext, ThemeContext, ToastContext
│       ├── pages/                   # 21 routed pages (4 dashboards, events, QR, analytics, etc.)
│       └── services/api.ts          # Typed fetch client
├── CMakeLists.txt
├── Dockerfile                       # Multi-stage Docker build (Node + CMake + Ubuntu runtime)
├── render.yaml                      # Render Blueprint with persistent disk at /data
├── .env.example
└── .gitignore
```

## Environment Variables

Copy `.env.example` to `.env` for local development. `backend/include/eventflow/config.hpp` loads `.env` at server startup without overriding existing environment variables.

| Variable | Default | Description |
| :--- | :--- | :--- |
| `PORT` | `8080` | HTTP server port (Render injects `PORT` automatically) |
| `HOST` | `0.0.0.0` | Bind address |
| `PUBLIC_DIR` | `./public` | Directory containing compiled frontend static assets |
| `DB_PATH` | `./data/eventflow.db` | SQLite database file path (`/data/eventflow.db` on Render) |
| `JWT_SECRET` | — | Secret key for signing/security configuration |
| `SESSION_TTL_HOURS` | `24` | Session token expiration window in hours |
| `DEMO_MODE` | `true` | Seeds fictional demo events, venues, and demo accounts when `true` |
| `ADMIN_EMAIL` | — | Admin account email seeded on first startup |
| `ADMIN_PASSWORD` | — | Admin account password seeded on first startup (overrides default demo password) |
| `RESET_ADMIN` | `false` | Set to `true` (or run `./eventflow_server --reset-admin`) to update admin credentials in an existing database |
| `GEMINI_API_KEY` | — | Google Gemini API key (free tier supported) for the AI assistant |

## Local Run Steps

### 1. Configure `.env`
```bash
cp .env.example .env
# Edit .env and set ADMIN_EMAIL, ADMIN_PASSWORD, JWT_SECRET, and optionally GEMINI_API_KEY
```

### 2. Build the Frontend
```bash
cd frontend
npm install
npm run build
rm -rf ../public && cp -r dist ../public
cd ..
```

### 3. Build & Run the C++17 Backend
**With CMake (macOS / Linux / Windows):**
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/eventflow_server
```

**Direct `clang++` on macOS (with Homebrew OpenSSL):**
```bash
clang++ -std=c++17 -O2 -DCPPHTTPLIB_OPENSSL_SUPPORT \
  -Ibackend/include -I/opt/homebrew/opt/openssl@3/include \
  -L/opt/homebrew/opt/openssl@3/lib \
  backend/src/*.cpp -lsqlite3 -lssl -lcrypto -lpthread \
  -o eventflow_server
./eventflow_server
```

Open `http://localhost:8080` in your browser.

## Render Deployment Steps

1. Push this repository to GitHub (on branch `main`).
2. In the Render Dashboard, click **New → Blueprint** (or **New → Web Service** with Docker runtime) and select your GitHub repository.
3. Render automatically reads `render.yaml` and builds the multi-stage `Dockerfile` (compiling React and C++17 into a single container).
4. In Render's **Environment** tab, provide values for the `sync: false` secrets:
   - `JWT_SECRET`
   - `ADMIN_EMAIL`
   - `ADMIN_PASSWORD`
   - `GEMINI_API_KEY` (optional; if omitted, the AI assistant uses a live SQLite fallback)
5. **Persistent Storage**: `render.yaml` configures a Persistent Disk mounted at `/data` with `DB_PATH=/data/eventflow.db` (note: Render Persistent Disks require a paid instance plan such as `starter`; if deploying on Render's `free` plan without a disk, SQLite data resets on container restart).
6. Health checks run against `GET /api/health`.
