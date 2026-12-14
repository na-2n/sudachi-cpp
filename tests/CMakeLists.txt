add_executable(sudachi_tests sudachi_tests.cpp)
target_link_libraries(sudachi_tests PRIVATE sudachi::sudachi)
# Small test dictionaries shipped with sudachi.rs.
target_compile_definitions(sudachi_tests PRIVATE
    SUDACHI_TEST_RESOURCES="${PROJECT_SOURCE_DIR}/vendor/sudachi.rs/sudachi/tests/resources")
add_test(NAME sudachi_tests COMMAND sudachi_tests)
