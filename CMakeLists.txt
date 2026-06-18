cmake_minimum_required(VERSION 3.14)
project(OrderBook VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4)
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2 /Ob2 /DNDEBUG")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} /Zi")
else()
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG -march=native")
    set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -fsanitize=address,undefined")
    add_link_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)
endif()

include(FetchContent)

FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI
    GIT_TAG v5.0.0
)
FetchContent_MakeAvailable(ftxui)

add_library(order_book_lib
    src/order_book.cpp
    src/matching_engine.cpp
    src/order_generator.cpp
    src/metrics.cpp
    src/display.cpp
    src/csv_loader.cpp
)
target_include_directories(order_book_lib PUBLIC include/)
target_link_libraries(order_book_lib
    PUBLIC
        ftxui::screen
        ftxui::dom
        ftxui::component
)

add_executable(order_book src/main.cpp)
target_link_libraries(order_book PRIVATE order_book_lib)

enable_testing()

add_executable(order_book_tests
    tests/unit/test_smoke.cpp
    tests/unit/test_order_add.cpp
    tests/unit/test_matching.cpp
    tests/unit/test_cancel.cpp
    tests/unit/test_edge_cases.cpp
    tests/integration/test_trading_session.cpp
    tests/integration/test_invariants.cpp
    tests/integration/test_optional_extensions.cpp
    tests/stress/test_stress.cpp
    tests/performance/benchmark.cpp
)
target_link_libraries(order_book_tests PRIVATE order_book_lib GTest::gtest_main)
target_compile_definitions(order_book_tests PRIVATE PROJECT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
include(GoogleTest)
gtest_discover_tests(order_book_tests
    PROPERTIES WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
)
