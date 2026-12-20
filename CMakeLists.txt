cmake_minimum_required(VERSION 3.16)
project(Wordle LANGUAGES CXX)

# Стандарт C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Предупреждения
if (MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# --- cpp-httplib (header-only) через FetchContent ---
include(FetchContent)
find_package(Threads REQUIRED)
FetchContent_Declare(
    cpp_httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG        v0.18.3
)
set(HTTPLIB_REQUIRE_OPENSSL OFF CACHE BOOL "" FORCE)
set(HTTPLIB_REQUIRE_ZLIB    OFF CACHE BOOL "" FORCE)
set(HTTPLIB_COMPILE         OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(cpp_httplib)

# --- Основной исполняемый файл ---
add_executable(server
    src/main.cpp
    src/dictionary.cpp    
    src/word_checker.cpp
)
target_include_directories(server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(server PRIVATE httplib::httplib Threads::Threads)
target_sources(server PRIVATE src/game_session.cpp)

# На Windows нужен Winsock
if (WIN32)
    target_link_libraries(server PRIVATE ws2_32 bcrypt)
endif()

# Пути к ресурсам задаются относительно рабочего каталога запуска.\n\n# --- Тесты ---
enable_testing()
add_subdirectory(tests)
