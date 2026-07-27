cmake_minimum_required(VERSION 3.20)

project(spotfetch LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(CURL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(OpenSSL REQUIRED)

include(FetchContent)

set(FETCHCONTENT_UPDATES_DISCONNECTED ON)

FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
    GIT_TAG v7.0.1
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(ftxui)

add_executable(spotfetch
    src/main.cpp
    src/app.cpp
    src/renderer.cpp
    src/http_client.cpp
    src/spotify_client.cpp
    src/pkce.cpp
    src/auth.cpp
    src/callback_server.cpp
    src/token_store.cpp
    src/config.cpp
    src/command_queue.cpp
    src/theme.cpp
)

target_include_directories(
    spotfetch
    PRIVATE
    include
)

target_link_libraries(
    spotfetch
    PRIVATE
    CURL::libcurl
    nlohmann_json::nlohmann_json
    OpenSSL::Crypto
    ftxui::screen
    ftxui::dom
    ftxui::component
)

install(
    TARGETS spotfetch
    RUNTIME DESTINATION bin
)
