cmake_minimum_required(VERSION 3.20)
project(ApexSkate3D VERSION 1.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(APEX_BUILD_TESTS "Build unit and integration tests" ON)

include(FetchContent)

# ------------------------------------------------------------------------------
# External Dependencies via FetchContent
# ------------------------------------------------------------------------------
set(FETCHCONTENT_QUIET OFF)

# 1. GLFW (Windowing & Input)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

# 2. GLM (3D Mathematics)
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
)

# 3. nlohmann/json (Save profiles, challenges, config)
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
    GIT_SHALLOW TRUE
)

# 4. Dear ImGui (HUD, Menus, Replay Scrubber, Graphics Inspector)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
    GIT_SHALLOW TRUE
)

# 5. miniaudio (Cross-platform procedural audio engine)
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.21
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw glm nlohmann_json imgui miniaudio)

# Build Dear ImGui static library (with GLFW + OpenGL3 backends)
add_library(imgui_lib STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui_lib PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui_lib PUBLIC glfw)

# OpenGL package
find_package(OpenGL REQUIRED)

# ------------------------------------------------------------------------------
# Core Simulation & World Library (headless-testable, no GL context required)
# ------------------------------------------------------------------------------
add_library(ApexSkateCore STATIC
    src/core/MathUtils.cpp
    src/core/ProfileSave.cpp
    src/physics/SpatialBVH.cpp
    src/physics/SkatePhysics.cpp
    src/game/TrickSystem.cpp
    src/game/ReplaySystem.cpp
    src/game/ChallengeSystem.cpp
    src/world/WorldGenerator.cpp
    src/render/MeshBuilder.cpp
    src/render/ProceduralTextures.cpp
    src/audio/AudioEngine.cpp
)

target_include_directories(ApexSkateCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${miniaudio_SOURCE_DIR}
)

target_link_libraries(ApexSkateCore PUBLIC
    glm::glm
    nlohmann_json::nlohmann_json
)

if(UNIX AND NOT APPLE)
    target_link_libraries(ApexSkateCore PUBLIC pthread dl m)
elseif(APPLE)
    target_link_libraries(ApexSkateCore PUBLIC
        "-framework CoreFoundation"
        "-framework CoreAudio"
        "-framework AudioToolbox"
    )
endif()

if(MSVC)
    target_compile_options(ApexSkateCore PRIVATE /W3 /MP /bigobj)
    target_compile_definitions(ApexSkateCore PUBLIC NOMINMAX _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(ApexSkateCore PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

# ------------------------------------------------------------------------------
# Main 3D Game Executable (Renderer + Window + ImGui + Full Game Loop)
# ------------------------------------------------------------------------------
add_executable(ApexSkate3D
    src/main.cpp
    src/render/GLApi.cpp
    src/render/Shader.cpp
    src/render/PBRRenderer.cpp
    src/render/ParticleSystem.cpp
    src/game/SkaterModel.cpp
    src/game/CameraController.cpp
    src/game/GameApp.cpp
    src/ui/HudOverlay.cpp
)

target_include_directories(ApexSkate3D PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(ApexSkate3D PRIVATE
    ApexSkateCore
    glfw
    imgui_lib
    OpenGL::GL
)

if(MSVC)
    target_compile_options(ApexSkate3D PRIVATE /W3 /MP /bigobj)
else()
    target_compile_options(ApexSkate3D PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
endif()

# ------------------------------------------------------------------------------
# Automated Test Suite (GoogleTest)
# ------------------------------------------------------------------------------
if(APEX_BUILD_TESTS)
    enable_testing()
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.15.2
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(googletest)

    add_executable(ApexSkateTests
        tests/test_bvh.cpp
        tests/test_physics.cpp
        tests/test_tricks.cpp
        tests/test_world.cpp
        tests/test_procedural.cpp
        tests/test_replay_save.cpp
    )

    target_link_libraries(ApexSkateTests PRIVATE
        ApexSkateCore
        GTest::gtest_main
    )

    if(MSVC)
        target_compile_options(ApexSkateTests PRIVATE /W3 /MP)
    else()
        target_compile_options(ApexSkateTests PRIVATE -Wall -Wextra -Wno-unused-parameter)
    endif()

    include(GoogleTest)
    gtest_discover_tests(ApexSkateTests)
endif()
