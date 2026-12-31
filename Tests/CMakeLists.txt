cmake_minimum_required(VERSION 3.21)
project(BlazeRunTests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_executable(test_nav_engine
    test_nav_engine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Libs/Sources/NavEngine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Libs/Sources/NavRouteLoader.cpp
)

target_include_directories(test_nav_engine PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Libs/Header
    ${CMAKE_CURRENT_SOURCE_DIR}/../../una-sdk/Libs/Header
)

target_compile_options(test_nav_engine PRIVATE -Wall -Wextra -Wno-unused-parameter)

add_test(NAME NavEngineTests COMMAND test_nav_engine)

add_executable(test_run_profile
    test_run_profile.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Libs/Sources/RunProfile.cpp
)

target_include_directories(test_run_profile PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Libs/Header
    ${CMAKE_CURRENT_SOURCE_DIR}/../../una-sdk/Libs/Header
)

target_compile_options(test_run_profile PRIVATE -Wall -Wextra -Wno-unused-parameter)

add_test(NAME RunProfileTests COMMAND test_run_profile)

add_executable(test_auto_pause
    test_auto_pause.cpp
)

target_include_directories(test_auto_pause PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Libs/Header
)

target_compile_options(test_auto_pause PRIVATE -Wall -Wextra -Wno-unused-parameter)

add_test(NAME AutoPauseTests COMMAND test_auto_pause)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    add_test(
        NAME MemoryProfileTests
        COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/../../una-app-kit/python/check_memory_profile.py
            --cmake ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Apps/RunLVGL-CMake/CMakeLists.txt
            --gui-elf ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Apps/RunLVGL-CMake/build/BlazeRunGUI.elf
            --service-elf ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Apps/RunLVGL-CMake/build/BlazeRunService.elf
            --sim-bin ${CMAKE_CURRENT_SOURCE_DIR}/../Software/Apps/LVGL-GUI/simulator/build/bin/BlazeRunSimulator
            --max-ram-pct 90
            --max-lvgl-pct 85
    )
endif()
