cmake_minimum_required(VERSION 3.10)
project(my-jetson-app LANGUAGES CXX CUDA)

# Find CUDA toolkit
find_package(CUDA REQUIRED)

# Add CUDA include directories
include_directories(${CUDA_INCLUDE_DIRS})

# Find jetson-utils
find_package(jetson-utils REQUIRED)

# Your executable
add_executable(my-app src/main.cpp)

# Link against jetson-utils
target_link_libraries(my-app jetson-utils ${CUDA_LIBRARIES})

set_target_properties(my-app PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
)
