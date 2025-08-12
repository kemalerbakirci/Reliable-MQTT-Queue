cmake_minimum_required(VERSION 3.16)
project(ReliableQueue VERSION 1.0.0 LANGUAGES CXX)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler flags
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Include directories
include_directories(include)

# Header-only library (interface library)
add_library(ReliableQueue INTERFACE)
target_include_directories(ReliableQueue INTERFACE 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_compile_features(ReliableQueue INTERFACE cxx_std_17)

# Source files (for documentation and IDE support)
set(HEADER_FILES
    include/delivery_context.hpp
    include/retry_policy.hpp
    include/idempotency_store.hpp
    include/dead_letter_queue.hpp
    include/reliable_queue.hpp
)

set(SOURCE_FILES
    src/delivery_context.cpp
    src/retry_policy.cpp
    src/idempotency_store.cpp
    src/dead_letter_queue.cpp
    src/reliable_queue.cpp
)

# Example executable
add_executable(ingest_simulator examples/ingest_simulator.cpp ${HEADER_FILES})
target_link_libraries(ingest_simulator ReliableQueue)

# Test executables
add_executable(test_queue tests/test_queue.cpp ${HEADER_FILES})
target_link_libraries(test_queue ReliableQueue)

add_executable(test_idempotency tests/test_idempotency.cpp ${HEADER_FILES})
target_link_libraries(test_idempotency ReliableQueue)

add_executable(test_retry tests/test_retry.cpp ${HEADER_FILES})
target_link_libraries(test_retry ReliableQueue)

add_executable(test_dlq tests/test_dlq.cpp ${HEADER_FILES})
target_link_libraries(test_dlq ReliableQueue)

# Custom target to run all tests
add_custom_target(run_tests
    COMMAND test_queue
    COMMAND test_idempotency  
    COMMAND test_retry
    COMMAND test_dlq
    DEPENDS test_queue test_idempotency test_retry test_dlq
    COMMENT "Running all tests"
)

# Installation (optional)
install(TARGETS ReliableQueue
    EXPORT ReliableQueueTargets
    INCLUDES DESTINATION include
)

install(FILES ${HEADER_FILES}
    DESTINATION include/reliable_queue
)

install(EXPORT ReliableQueueTargets
    FILE ReliableQueueTargets.cmake
    DESTINATION lib/cmake/ReliableQueue
)

# Package configuration
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    ReliableQueueConfigVersion.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES 
    ${CMAKE_CURRENT_BINARY_DIR}/ReliableQueueConfigVersion.cmake
    DESTINATION lib/cmake/ReliableQueue
)