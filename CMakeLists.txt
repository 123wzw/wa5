cmake_minimum_required(VERSION 3.10)
project(fluid_sim CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -march=native -Wall -Wextra")

find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(glfw3 REQUIRED)
find_package(Threads REQUIRED)

find_package(Curses REQUIRED)
include_directories(${CURSES_INCLUDE_DIR})

include_directories(${OPENGL_INCLUDE_DIRS} ${GLEW_INCLUDE_DIRS})

file(GLOB SOURCES "src/*.cpp")

add_executable(fluid_sim ${SOURCES})

target_link_libraries(fluid_sim
    ${OPENGL_LIBRARIES}
    ${GLEW_LIBRARIES}
    glfw
    Threads::Threads
    ${CURSES_LIBRARIES}
)

if(APPLE)
    target_compile_definitions(fluid_sim PRIVATE APPLE)
    target_link_libraries(fluid_sim "-framework OpenGL")
endif()
