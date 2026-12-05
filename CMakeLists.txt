cmake_minimum_required(VERSION 3.24)
project(ReclaimedFrontierCore LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

add_library(ReclaimedFrontierCore STATIC
    Source/ReclaimedFrontierCore/Private/CheckpointCodec.cpp
    Source/ReclaimedFrontierCore/Private/SurvivalSession.cpp
)

target_include_directories(ReclaimedFrontierCore
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/ReclaimedFrontierCore/Public"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/ReclaimedFrontierCore/Private"
)

if(MSVC)
    string(REGEX REPLACE "/EH[sc]+" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
    target_compile_options(ReclaimedFrontierCore PUBLIC /utf-8 /W4 /WX /EHs-c- /D_HAS_EXCEPTIONS=0)
endif()

add_executable(ReclaimedFrontierTests
    tests/SurvivalSessionTests.cpp
)

target_link_libraries(ReclaimedFrontierTests PRIVATE ReclaimedFrontierCore)
target_compile_definitions(ReclaimedFrontierTests PRIVATE
    RF_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Content/Data"
)

add_test(NAME ReclaimedFrontierCoreTests COMMAND ReclaimedFrontierTests)
