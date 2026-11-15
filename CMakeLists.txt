cmake_minimum_required(VERSION 3.16)
project(scsp_attack_envelope LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(scsp_attack_envelope STATIC
    src/scsp_attack_envelope.cpp
)
target_include_directories(scsp_attack_envelope PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_compile_options(scsp_attack_envelope PRIVATE -Wall -Wextra -Wpedantic)

add_executable(test_vectors
    tests/test_vectors.cpp
)
target_link_libraries(test_vectors PRIVATE scsp_attack_envelope)
target_compile_options(test_vectors PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_test(NAME scsp_attack_vectors
    COMMAND test_vectors ${CMAKE_CURRENT_SOURCE_DIR}/vectors
)
