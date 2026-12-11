add_library(common
    src/version.cpp
    src/split.cpp
    src/struct/stack_vector/error.cpp
)

target_include_directories(common
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_subdirectory(tests/ut)
