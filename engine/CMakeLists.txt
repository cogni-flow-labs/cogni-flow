cmake_minimum_required(VERSION 3.10)
project(cogni-flow)

if(POLICY CMP0074)
  cmake_policy(SET CMP0074 NEW)
endif()

# Force MinGW to use modern Windows 10 Networking APIs for the web server
add_compile_definitions(_WIN32_WINNT=0x0A00)

# Enforce memory stack alignment to prevent MinGW AVX vector instruction segmentation faults
add_compile_options(-mstackrealign)

# External Libraries
find_package(OpenCV REQUIRED)
find_package(httplib CONFIG REQUIRED)

# Compile the executable
add_executable(cogni_flow_engine main.cpp)

# Link OpenCV, Web Server, and native Windows Socket library (ws2_32)
target_link_libraries(cogni_flow_engine PRIVATE ${OpenCV_LIBS} httplib::httplib ws2_32)

# Automate the deployment of AI models to the build directory during compilation
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/models DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# Reaches out of the engine folder to grab the React build and copy it into the build folder
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/../dist DESTINATION ${CMAKE_CURRENT_BINARY_DIR})