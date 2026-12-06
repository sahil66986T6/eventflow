cmake_minimum_required(VERSION 3.16)
project(eventflow VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)

add_executable(eventflow_server
    backend/src/main.cpp
    backend/src/database.cpp
    backend/src/auth.cpp
    backend/src/seed.cpp
    backend/src/routes_auth.cpp
    backend/src/routes_events.cpp
    backend/src/routes_registrations.cpp
    backend/src/routes_admin.cpp
    backend/src/routes_ai.cpp
)

target_include_directories(eventflow_server PRIVATE
    ${CMAKE_SOURCE_DIR}/backend/include
)

target_compile_definitions(eventflow_server PRIVATE
    CPPHTTPLIB_OPENSSL_SUPPORT
)

target_link_libraries(eventflow_server PRIVATE
    SQLite::SQLite3
    OpenSSL::SSL
    OpenSSL::Crypto
    Threads::Threads
)

if(APPLE)
    target_link_libraries(eventflow_server PRIVATE "-framework CoreFoundation" "-framework Security")
endif()
