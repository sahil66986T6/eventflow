# Stage 1: Build React + TypeScript + Tailwind frontend
FROM node:20-alpine AS frontend-builder
WORKDIR /app/frontend
COPY frontend/package*.json ./
RUN npm ci
COPY frontend/ ./
RUN npm run build

# Stage 2: Compile C++17 backend with CMake
FROM ubuntu:24.04 AS backend-builder
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    libsqlite3-dev \
    libssl-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY CMakeLists.txt ./
COPY backend/ ./backend/
RUN cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j$(nproc)

# Stage 3: Minimal production runtime
FROM ubuntu:24.04 AS runtime
RUN apt-get update && apt-get install -y --no-install-recommends \
    libsqlite3-0 \
    libssl3 \
    ca-certificates \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
RUN mkdir -p /data /app/public

COPY --from=backend-builder /app/build/eventflow_server /app/eventflow_server
COPY --from=frontend-builder /app/frontend/dist /app/public

ENV HOST=0.0.0.0
ENV PORT=8080
ENV PUBLIC_DIR=/app/public
ENV DB_PATH=/data/eventflow.db
ENV DEMO_MODE=true

EXPOSE 8080

CMD ["/app/eventflow_server"]
