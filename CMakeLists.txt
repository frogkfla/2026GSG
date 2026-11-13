cmake_minimum_required(VERSION 3.25)
project(LifeCultivator LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Keep all third-party windowing and OpenGL-loader code in-tree and static,
# so the game does not need separate GLFW/GLEW DLLs at runtime.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static third-party libraries" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
set(GLEW_X11 OFF CACHE BOOL "" FORCE)
set(BUILD_UTILS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)
add_subdirectory(third_party/glew/build/cmake EXCLUDE_FROM_ALL)

find_package(OpenGL REQUIRED)

set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/BaseProject_SE/SimpleGame")
add_executable(SimpleGame
    "${GAME_DIR}/SimpleGame.cpp"
    "${GAME_DIR}/Renderer.cpp"
    "${GAME_DIR}/ModelAssetLoader.cpp"
    "${GAME_DIR}/Platform.cpp"
)
target_include_directories(SimpleGame PRIVATE
    "${GAME_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/glew/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party"
)
target_link_libraries(SimpleGame PRIVATE glfw glew_s OpenGL::GL)
target_compile_definitions(SimpleGame PRIVATE GLEW_STATIC)
if(MSVC)
    target_compile_options(SimpleGame PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(SimpleGame PRIVATE -Wall -Wextra -Wpedantic)
endif()
# Keep content next to the executable so launch location does not affect loading.
add_custom_command(TARGET SimpleGame POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${GAME_DIR}/Shaders" "$<TARGET_FILE_DIR:SimpleGame>/Shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${GAME_DIR}/Assets" "$<TARGET_FILE_DIR:SimpleGame>/Assets"
    VERBATIM
)
