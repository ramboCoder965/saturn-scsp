cmake_minimum_required(VERSION 3.16)
project(saturn_scsp LANGUAGES CXX)

# Independent Sega Saturn SCSP components (see README.md and docs/COMPONENTS.md):
#   saturn_scsp::attack_envelope  attack-phase envelope generator (this repository's own model)
#   saturn_scsp::slot_voice       32-slot PCM/FM/LFO/noise voice renderer (independent_scsp namespace)
#   saturn_scsp::delay            header-only executor for the measured DELAY DSP profile (delay_research namespace)
#   saturn_scsp::scsp             all of the above
# The component sources are kept byte-identical to their provenance records; build settings live here only.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Tests and tools default on only when this is the top-level project (not when a game adds it with
# add_subdirectory).
set(_saturn_scsp_top OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(_saturn_scsp_top ON)
endif()
option(SATURN_SCSP_BUILD_TESTS "Build the component regression tests" ${_saturn_scsp_top})
option(SATURN_SCSP_BUILD_TOOLS "Build the slot-voice render command-line tool" ${_saturn_scsp_top})
option(SATURN_SCSP_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer (GCC/Clang)" OFF)

# Warning flags for this repository's own targets (GCC/Clang; MSVC uses /W4).
function(saturn_scsp_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()
if(SATURN_SCSP_SANITIZE AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# Attack envelope (original component of this repository).
add_library(scsp_attack_envelope STATIC src/scsp_attack_envelope.cpp)
target_include_directories(scsp_attack_envelope PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
saturn_scsp_warnings(scsp_attack_envelope)
add_library(saturn_scsp::attack_envelope ALIAS scsp_attack_envelope)

# Slot voice. Consumers include <independent_slot_voice/slot_voice.hpp>; the source includes its header by bare
# name, so the component directory is a private include path.
add_library(scsp_slot_voice STATIC src/independent_slot_voice.cpp)
target_include_directories(scsp_slot_voice
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/independent_slot_voice)
saturn_scsp_warnings(scsp_slot_voice)
add_library(saturn_scsp::slot_voice ALIAS scsp_slot_voice)

# DELAY executor (header-only). Its headers include each other by bare name, so consumers get the component
# directory too; include <independent_delay/delay_executor.hpp>.
add_library(scsp_delay INTERFACE)
target_include_directories(scsp_delay INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include/independent_delay)
add_library(saturn_scsp::delay ALIAS scsp_delay)

# Everything.
add_library(saturn_scsp_all INTERFACE)
target_link_libraries(saturn_scsp_all INTERFACE scsp_attack_envelope scsp_slot_voice scsp_delay)
add_library(saturn_scsp::scsp ALIAS saturn_scsp_all)

if(SATURN_SCSP_BUILD_TOOLS)
    # Renders a register/RAM input file to WAV with the slot voice (see the tool's usage text).
    add_executable(scsp_slot_voice_render src/independent_slot_voice_render.cpp)
    target_include_directories(scsp_slot_voice_render PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/independent_slot_voice)
    target_link_libraries(scsp_slot_voice_render PRIVATE scsp_slot_voice)
    saturn_scsp_warnings(scsp_slot_voice_render)
endif()

if(SATURN_SCSP_BUILD_TESTS)
    enable_testing()

    # Attack envelope against the local reference vectors (private: their redistribution rights are not cleared,
    # see README.md). Skipped when the vectors are not present.
    add_executable(test_vectors tests/test_vectors.cpp)
    target_link_libraries(test_vectors PRIVATE scsp_attack_envelope)
    saturn_scsp_warnings(test_vectors)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/vectors)
        add_test(NAME scsp_attack_vectors COMMAND test_vectors ${CMAKE_CURRENT_SOURCE_DIR}/vectors)
    endif()

    # Slot voice state contract (the component's own test).
    add_executable(slot_voice_state_contract tests/independent_slot_voice/state_contract.cpp)
    target_include_directories(slot_voice_state_contract PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include/independent_slot_voice)
    target_link_libraries(slot_voice_state_contract PRIVATE scsp_slot_voice)
    saturn_scsp_warnings(slot_voice_state_contract)
    add_test(NAME slot_voice_state_contract COMMAND slot_voice_state_contract)

    # DELAY component tests (the component's own four suites).
    foreach(suite arithmetic parameters resource executor)
        add_executable(delay_${suite}_test tests/independent_delay/${suite}_test.cpp)
        target_link_libraries(delay_${suite}_test PRIVATE scsp_delay)
        saturn_scsp_warnings(delay_${suite}_test)
        add_test(NAME delay_${suite} COMMAND delay_${suite}_test)
    endforeach()

    # Interface check: one translation unit that includes every public header through the namespaced targets.
    add_executable(saturn_scsp_consumer tests/consumer_test.cpp)
    target_link_libraries(saturn_scsp_consumer PRIVATE saturn_scsp::scsp)
    saturn_scsp_warnings(saturn_scsp_consumer)
    add_test(NAME saturn_scsp_consumer COMMAND saturn_scsp_consumer)
endif()
