cmake_minimum_required(VERSION 3.20)

project(Ove LANGUAGES CXX)

# ---------------------------------------------------------------------
# C++ Standard
# ---------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------
# Project-wide compile/link options
# ---------------------------------------------------------------------

add_library(project_options INTERFACE)

target_compile_options(project_options INTERFACE
    -g
    -Wall
    -Wextra
    -fsanitize=address
)

target_compile_definitions(project_options INTERFACE
    OSL_COLORFUL
)

target_link_options(project_options INTERFACE
    -fsanitize=address
)

# ---------------------------------------------------------------------
# Library
# ---------------------------------------------------------------------

file(GLOB_RECURSE OVE_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/engine/*.cpp"
	"${PROJECT_SOURCE_DIR}/src/engine/internal/*.cpp"
)

add_library(ove STATIC ${OVE_SOURCES})

target_include_directories(ove
    PUBLIC
        "${PROJECT_SOURCE_DIR}/include"
        "D:/Stuffs/C_C++/include"
        "C:/VulkanSDK/1.4.335.0/Include"
        "D:/Stuffs/C_C++/glfw-3.4.bin.WIN64/include"
)

target_link_libraries(ove
    PRIVATE
        project_options
)

# ---------------------------------------------------------------------
# Executable
# ---------------------------------------------------------------------

file(GLOB APP_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/*.cpp"
)

add_executable(main ${APP_SOURCES})

set_target_properties(main PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${PROJECT_SOURCE_DIR}/out"
)

target_include_directories(main
    PRIVATE
        "${PROJECT_SOURCE_DIR}/include"
        "D:/Stuffs/C_C++/include"
        "C:/VulkanSDK/1.4.335.0/Include"
        "D:/Stuffs/C_C++/glfw-3.4.bin.WIN64/include"
)

target_link_directories(main
    PRIVATE
        "C:/VulkanSDK/1.4.335.0/Lib"
        "D:/Stuffs/C_C++/glfw-3.4.bin.WIN64/lib-mingw-w64"
)

target_link_libraries(main
    PRIVATE
        project_options
        ove
        vulkan-1
        glfw3
        gdi32
)