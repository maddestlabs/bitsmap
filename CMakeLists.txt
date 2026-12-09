cmake_minimum_required(VERSION 3.20)
project(bitsmap VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(EMSCRIPTEN)
    set(BITSMAP_CLI_DEFAULT OFF)
    set(BITSMAP_APP_DEFAULT ON)
else()
    set(BITSMAP_CLI_DEFAULT ON)
    set(BITSMAP_APP_DEFAULT ON)
endif()

option(BITSMAP_BUILD_CLI "Build standalone bitsmap-cli executable"                 ${BITSMAP_CLI_DEFAULT})
option(BITSMAP_BUILD_APP "Build bitsmap native/WASM GUI studio (GLFW + GL + Clay)" ${BITSMAP_APP_DEFAULT})

# ------------------------------------------------------------------------------
# 1. bitsmap_core (STATIC — dogfoods single_include/bitsmap.hpp)
#    Zero external dependencies, pure C++20.
# ------------------------------------------------------------------------------
add_library(bitsmap_core STATIC
    src/core/bitsmap_impl.cpp
)
add_library(bitsmap::core ALIAS bitsmap_core)

target_include_directories(bitsmap_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/single_include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

if(MSVC)
    target_compile_options(bitsmap_core PRIVATE /W4 /permissive- /wd4244 /wd4267 /wd4324 /wd4100)
    target_compile_definitions(bitsmap_core PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
    target_compile_options(bitsmap_core PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# ------------------------------------------------------------------------------
# 2. bitsmap-cli (standalone console executable for scripting & batch work)
# ------------------------------------------------------------------------------
if(BITSMAP_BUILD_CLI AND NOT EMSCRIPTEN AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/cli/main.cpp")
    add_executable(bitsmap-cli
        src/cli/main.cpp
    )
    target_include_directories(bitsmap-cli PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb
    )
    target_link_libraries(bitsmap-cli PRIVATE bitsmap::core)
    if(MSVC)
        target_compile_options(bitsmap-cli PRIVATE /W4 /permissive- /wd4244 /wd4267 /wd4100)
        target_compile_definitions(bitsmap-cli PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX)
    else()
        target_compile_options(bitsmap-cli PRIVATE -Wall -Wextra)
    endif()
endif()

# ------------------------------------------------------------------------------
# 3. bitsmap (Native + WASM GUI Studio — GLFW + OpenGL/GLES2 + Clay)
# ------------------------------------------------------------------------------
if(BITSMAP_BUILD_APP AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/app/main.cpp")
    if(EMSCRIPTEN)
        add_executable(bitsmap
            src/app/main.cpp
            src/app/bitsmap_ui.cpp
            src/app/terminus_aa_font.cpp
        )
        target_include_directories(bitsmap PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clay
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb
        )
        target_link_libraries(bitsmap PRIVATE bitsmap::core)
        set_target_properties(bitsmap PROPERTIES
            OUTPUT_NAME "index"
            SUFFIX ".html"
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/dist-web"
            LINK_FLAGS "-O3 -sUSE_GLFW=3 -sLEGACY_GL_EMULATION=1 -sALLOW_MEMORY_GROWTH=1 -sNO_EXIT_RUNTIME=1 -sEXPORTED_FUNCTIONS=['_main','_malloc','_free','_bitsmap_load_image_bytes','_bitsmap_resize'] -sEXPORTED_RUNTIME_METHODS=['HEAPU8','lengthBytesUTF8','stringToUTF8','UTF8ToString'] --shell-file ${CMAKE_CURRENT_SOURCE_DIR}/web/app_shell.html"
        )
    else()
        include(FetchContent)
        set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

        FetchContent_Declare(
            glfw
            GIT_REPOSITORY https://github.com/glfw/glfw.git
            GIT_TAG 3.4
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(glfw)

        add_executable(bitsmap
            src/app/main.cpp
            src/app/bitsmap_ui.cpp
            src/app/terminus_aa_font.cpp
        )
        target_include_directories(bitsmap PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clay
            ${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb
        )
        target_link_libraries(bitsmap PRIVATE bitsmap::core glfw)

        if(WIN32)
            set_target_properties(bitsmap PROPERTIES
                WIN32_EXECUTABLE TRUE
                LINK_FLAGS "/ENTRY:mainCRTStartup"
            )
            target_link_libraries(bitsmap PRIVATE opengl32 comdlg32 user32 gdi32)
        elseif(APPLE)
            target_link_libraries(bitsmap PRIVATE "-framework OpenGL")
        elseif(UNIX)
            target_link_libraries(bitsmap PRIVATE GL pthread dl m)
        endif()

        if(MSVC)
            target_compile_options(bitsmap PRIVATE /W4 /permissive- /wd4244 /wd4267 /wd4324 /wd4100)
            target_compile_definitions(bitsmap PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
        else()
            target_compile_options(bitsmap PRIVATE -Wall -Wextra -Wno-unused-parameter)
        endif()
    endif()
endif()
