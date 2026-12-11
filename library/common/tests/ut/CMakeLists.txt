add_executable(common_ut
    version_ut.cpp
)

add_executable(stack_vector_ut
    stack_vector_ut.cpp
)

add_executable(ring_buffer_ut
    ring_buffer_ut.cpp
)

target_link_libraries(common_ut
    PRIVATE
        common
        test_framework
)

target_link_libraries(stack_vector_ut
    PRIVATE
        common
        test_framework
)

target_link_libraries(ring_buffer_ut
    PRIVATE
        common
        test_framework
)

add_test(NAME common_ut COMMAND common_ut)
add_test(NAME stack_vector_ut COMMAND stack_vector_ut)
add_test(NAME ring_buffer_ut COMMAND ring_buffer_ut)
