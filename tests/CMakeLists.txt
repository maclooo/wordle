include(FetchContent)

FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)
find_package(Threads REQUIRED)

add_executable(test_word_checker
    test_word_checker.cpp
    ${CMAKE_SOURCE_DIR}/src/word_checker.cpp
)
target_include_directories(test_word_checker PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(test_word_checker PRIVATE GTest::gtest_main)
gtest_discover_tests(test_word_checker)

add_executable(test_dictionary
    test_dictionary.cpp
    ${CMAKE_SOURCE_DIR}/src/dictionary.cpp
)
target_include_directories(test_dictionary PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(test_dictionary PRIVATE GTest::gtest_main Threads::Threads)
gtest_discover_tests(test_dictionary)

add_executable(test_game_session
    test_game_session.cpp
    ${CMAKE_SOURCE_DIR}/src/game_session.cpp
    ${CMAKE_SOURCE_DIR}/src/dictionary.cpp
    ${CMAKE_SOURCE_DIR}/src/word_checker.cpp
)
target_include_directories(test_game_session PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(test_game_session PRIVATE GTest::gtest_main Threads::Threads)
gtest_discover_tests(test_game_session)
