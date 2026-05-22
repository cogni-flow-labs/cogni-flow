cmake_minimum_required(VERSION 3.10)
project(cogni-flow)

# FIX: Tell CMake to accept vcpkg's _ROOT routing shortcuts
if(POLICY CMP0074)
  cmake_policy(SET CMP0074 NEW)
endif()

# Force MinGW to use modern Windows 10 Networking APIs for the web server
add_compile_definitions(_WIN32_WINNT=0x0A00)

# Find our external vcpkg libraries
find_package(OpenCV REQUIRED)
find_package(httplib CONFIG REQUIRED)

# Compile the executable
add_executable(cogni_flow_engine main.cpp)

# Link OpenCV, Web Server, and native Windows Socket library (ws2_32)
target_link_libraries(cogni_flow_engine PRIVATE ${OpenCV_LIBS} httplib::httplib ws2_32)