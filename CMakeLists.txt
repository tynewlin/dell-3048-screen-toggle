cmake_minimum_required(VERSION 3.20)
project(dell-3048-screen-toggle VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core)

add_executable(dell-3048-screen-toggle src/main.cpp)
target_link_libraries(dell-3048-screen-toggle PRIVATE Qt6::Core)

install(TARGETS dell-3048-screen-toggle RUNTIME DESTINATION bin)
