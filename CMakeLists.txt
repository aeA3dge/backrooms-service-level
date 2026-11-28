cmake_minimum_required(VERSION 3.20)
project(Backrooms LANGUAGES C CXX)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw-3.4)

add_library(glad STATIC third_party/glad/src/glad.c)
target_include_directories(glad PUBLIC third_party/glad/include)

add_executable(Backrooms src/main.cpp)
target_compile_features(Backrooms PRIVATE cxx_std_17)
target_compile_definitions(Backrooms PRIVATE GLFW_INCLUDE_NONE)
target_include_directories(Backrooms SYSTEM PRIVATE third_party/glm)
target_link_libraries(Backrooms PRIVATE glad glfw)

add_custom_target(BackroomsShaders ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/shaders" "$<TARGET_FILE_DIR:Backrooms>/shaders"
    VERBATIM)
add_dependencies(Backrooms BackroomsShaders)
