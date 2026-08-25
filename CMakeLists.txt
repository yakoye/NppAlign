cmake_minimum_required(VERSION 3.20)
project(NppAlign VERSION 0.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(NppAlignCore STATIC
    src/AlignCore.cpp
)
target_include_directories(NppAlignCore PUBLIC src)

if(WIN32)
    add_library(NppAlign SHARED
        src/Plugin.cpp
        src/Dialog.cpp
    )
    target_include_directories(NppAlign PRIVATE src)
    target_link_libraries(NppAlign PRIVATE NppAlignCore user32)
    target_compile_definitions(NppAlign PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
    if(MSVC)
        target_compile_options(NppAlign PRIVATE /W4 /utf-8)
        target_compile_options(NppAlignCore PRIVATE /W4 /utf-8)
    endif()
    set_target_properties(NppAlign PROPERTIES PREFIX "" OUTPUT_NAME "NppAlign")
endif()

option(NPPALIGN_BUILD_TESTS "Build NppAlign core tests" ON)
if(NPPALIGN_BUILD_TESTS)
    enable_testing()
    add_executable(NppAlignCoreTests tests/test_align.cpp)
    target_link_libraries(NppAlignCoreTests PRIVATE NppAlignCore)
    add_test(NAME NppAlignCoreTests COMMAND NppAlignCoreTests)

    add_executable(NppAlignRegressionTests tests/test_regression.cpp)
    target_link_libraries(NppAlignRegressionTests PRIVATE NppAlignCore)
    add_test(NAME NppAlignRegressionTests COMMAND NppAlignRegressionTests)

    add_executable(NppAlignPropertyTests tests/test_properties.cpp)
    target_link_libraries(NppAlignPropertyTests PRIVATE NppAlignCore)
    add_test(NAME NppAlignPropertyTests COMMAND NppAlignPropertyTests)
endif()
