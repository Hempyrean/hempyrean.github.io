# CS 499 Milestones Two, Three, and Four: enhanced CS 330 mushroom desk scene
#
# Replaces the Visual Studio-only .vcxproj with a CMake build that works on
# Windows and Linux. These targets are built:
#   scene_tests      unit tests, no OpenGL or window needed
#   scene_benchmark  stress test for the scene graph, culling, and render
#                    queue (Milestone Three), no OpenGL needed
#   scene_db_tool    builds and checks the scene database (Milestone Four)
#   MushroomScene    the OpenGL program
#
# SQLite (Milestone Four): put sqlite3.c and sqlite3.h from the SQLite
# "amalgamation" download (https://www.sqlite.org/download.html) in
# third_party/sqlite. See third_party/sqlite/README.md. On Linux the
# system library (libsqlite3-dev) is used if those files are not there.
#
# Windows (Visual Studio 2022), from this folder:
#   cmake -S . -B build -A Win32
#   cmake --build build --config Debug
#   ctest --test-dir build -C Debug --output-on-failure
#   build\Debug\MushroomScene.exe
#   cmake --build build --config Release --target scene_benchmark
#   build\Release\scene_benchmark.exe
#
# Linux (needs libglfw3-dev, libglew-dev, and OpenGL dev packages):
#   cmake -S . -B build && cmake --build build
#   ctest --test-dir build --output-on-failure
#   ./build/MushroomScene
#
# Author: Mardi Hem

cmake_minimum_required(VERSION 3.16)
project(MushroomScene LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_APP "Build the OpenGL program" ON)
option(BUILD_TESTS "Build the unit tests" ON)
option(BUILD_BENCHMARK "Build the scene benchmark" ON)

# The SNHU framework code and third-party libraries stay in the original
# CS 330 project folder, one level up.
set(CS330_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." CACHE PATH "Original CS 330 project folder")
set(GLM_INCLUDE "${CS330_ROOT}/Libraries/glm")

if(MSVC)
    set(WARNINGS /W4 /permissive-)
else()
    set(WARNINGS -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# scene_core: every class that does not call OpenGL, so it can be tested
# ---------------------------------------------------------------------------
add_library(scene_core STATIC
    src/TextureRegistry.cpp
    src/MaterialLibrary.cpp
    src/LightingRig.cpp
    src/HardcodedSceneSource.cpp
    src/SceneValidator.cpp
    src/SceneGraph.cpp
    src/Frustum.cpp
    src/RenderQueue.cpp
    src/RenderPlanner.cpp
)
target_include_directories(scene_core PUBLIC src "${GLM_INCLUDE}")
target_compile_options(scene_core PRIVATE ${WARNINGS})

# ---------------------------------------------------------------------------
# SQLite (Milestone Four)
# ---------------------------------------------------------------------------
set(SQLITE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite")
if(EXISTS "${SQLITE_DIR}/sqlite3.c" AND EXISTS "${SQLITE_DIR}/sqlite3.h")
    # Build SQLite from the amalgamation with the safest options:
    #   OMIT_LOAD_EXTENSION   no way to load outside code into the database
    #   DQS=0                 "text" in double quotes is an error, not a string
    #   DEFAULT_FOREIGN_KEYS  foreign keys on for every connection
    #   USE_ALLOCA, THREADSAFE=1 are SQLite's normal recommended settings
    add_library(sqlite3 STATIC "${SQLITE_DIR}/sqlite3.c")
    target_include_directories(sqlite3 PUBLIC "${SQLITE_DIR}")
    target_compile_definitions(sqlite3 PUBLIC
        SQLITE_OMIT_LOAD_EXTENSION
        SQLITE_DQS=0
        SQLITE_DEFAULT_FOREIGN_KEYS=1
        SQLITE_THREADSAFE=1
        SQLITE_USE_ALLOCA)
    if(NOT WIN32)
        find_package(Threads REQUIRED)
        target_link_libraries(sqlite3 PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)
    endif()
    set(SQLITE_TARGET sqlite3)
    message(STATUS "SQLite: building from third_party/sqlite")
else()
    find_package(SQLite3 QUIET)
    if(NOT SQLite3_FOUND)
        message(FATAL_ERROR
            "SQLite was not found. Download the SQLite amalgamation zip from "
            "https://www.sqlite.org/download.html and copy sqlite3.c and sqlite3.h "
            "into third_party/sqlite (see third_party/sqlite/README.md).")
    endif()
    if(SQLite3_VERSION VERSION_LESS 3.37)
        message(FATAL_ERROR "SQLite 3.37 or newer is needed for STRICT tables (found ${SQLite3_VERSION}).")
    endif()
    set(SQLITE_TARGET SQLite::SQLite3)
    message(STATUS "SQLite: using system library ${SQLite3_VERSION}")
endif()

# scene_db: the database code, with no OpenGL, so it is tested too
add_library(scene_db STATIC
    src/SqliteHandle.cpp
    src/SceneDatabase.cpp
    src/SQLiteSceneSource.cpp
    src/TelemetryRecorder.cpp
)
target_link_libraries(scene_db PUBLIC scene_core ${SQLITE_TARGET})
target_compile_options(scene_db PRIVATE ${WARNINGS})

add_executable(scene_db_tool tools/SceneDbTool.cpp)
target_link_libraries(scene_db_tool PRIVATE scene_db)
target_compile_options(scene_db_tool PRIVATE ${WARNINGS})

# ---------------------------------------------------------------------------
# unit tests
# ---------------------------------------------------------------------------
if(BUILD_TESTS)
    enable_testing()
    add_executable(scene_tests
        tests/TestMain.cpp
        tests/TransformTests.cpp
        tests/TextureRegistryTests.cpp
        tests/MaterialAndLightingTests.cpp
        tests/SceneTests.cpp
        tests/SceneGraphTests.cpp
        tests/FrustumTests.cpp
        tests/RenderQueueTests.cpp
        tests/DatabaseTests.cpp
        tests/TelemetryTests.cpp
    )
    target_include_directories(scene_tests PRIVATE tests)
    target_link_libraries(scene_tests PRIVATE scene_core scene_db)
    # the database tests read database/schema.sql and the seed script
    target_compile_definitions(scene_tests PRIVATE
        SCENE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(scene_tests PRIVATE ${WARNINGS})
    add_test(NAME scene_tests COMMAND scene_tests)
endif()

# ---------------------------------------------------------------------------
# benchmark
# ---------------------------------------------------------------------------
if(BUILD_BENCHMARK)
    add_executable(scene_benchmark benchmark/SceneBenchmark.cpp)
    # scene_db for the optional --telemetry output (Milestone Four)
    target_link_libraries(scene_benchmark PRIVATE scene_core scene_db)
    target_compile_options(scene_benchmark PRIVATE ${WARNINGS})
endif()

# ---------------------------------------------------------------------------
# OpenGL program
# ---------------------------------------------------------------------------
if(BUILD_APP)
    find_package(OpenGL REQUIRED)

    add_executable(MushroomScene
        src/MainCode.cpp
        src/SceneManager.cpp
        src/TextureManager.cpp
        src/ViewManager.cpp
        src/ShapeMeshes.cpp
        "${CS330_ROOT}/Utilities/ShaderManager.cpp"
    )
    # ShapeMeshes is now the copy in src/ with the Milestone Three leak
    # fix, so the original 3DShapes folder is no longer on the path
    target_include_directories(MushroomScene PRIVATE
        src
        "${CS330_ROOT}/Utilities"
    )
    target_link_libraries(MushroomScene PRIVATE scene_core scene_db OpenGL::GL)

    if(WIN32)
        # use the GLEW and GLFW binaries bundled with the CS 330 project,
        # which are 32-bit builds
        if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
            message(FATAL_ERROR
                "The bundled GLFW and GLEW libraries are 32-bit. "
                "Configure with:  cmake -S . -B build -A Win32")
        endif()
        target_include_directories(MushroomScene PRIVATE
            "${CS330_ROOT}/Libraries/GLEW/include"
            "${CS330_ROOT}/Libraries/GLFW/include"
        )
        target_link_libraries(MushroomScene PRIVATE
            "${CS330_ROOT}/Libraries/GLEW/lib/Release/Win32/glew32.lib"
            "${CS330_ROOT}/Libraries/GLFW/lib-vc2022/glfw3.lib"
        )
        if(MSVC)
            target_link_options(MushroomScene PRIVATE /NODEFAULTLIB:MSVCRT)
        endif()
        add_custom_command(TARGET MushroomScene POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CS330_ROOT}/Libraries/GLEW/bin/Release/Win32/glew32.dll"
                "$<TARGET_FILE_DIR:MushroomScene>")
    else()
        find_package(glfw3 REQUIRED)
        find_package(GLEW REQUIRED)
        target_link_libraries(MushroomScene PRIVATE glfw GLEW::GLEW)
    endif()

    # the program loads shaders/ and textures/ relative to where it runs,
    # so copy them next to the executable and run it from there
    add_custom_command(TARGET MushroomScene POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders" "$<TARGET_FILE_DIR:MushroomScene>/shaders"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/textures" "$<TARGET_FILE_DIR:MushroomScene>/textures")

    # Build the scene database next to the program from the schema and
    # seed scripts (Milestone Four). The program only ever opens this
    # file read-only, so it is the build, not the program, that writes it.
    add_dependencies(MushroomScene scene_db_tool)
    add_custom_command(TARGET MushroomScene POST_BUILD
        COMMAND $<TARGET_FILE:scene_db_tool> create
            "$<TARGET_FILE_DIR:MushroomScene>/mushroom_scene.db"
            "${CMAKE_CURRENT_SOURCE_DIR}/database/schema.sql"
            "${CMAKE_CURRENT_SOURCE_DIR}/database/seed_mushroom_scene.sql"
        COMMENT "Building mushroom_scene.db from database/*.sql")

    if(MSVC)
        # start the program from the folder that holds shaders/ and textures/
        set_property(TARGET MushroomScene PROPERTY
            VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:MushroomScene>")
        set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT MushroomScene)
    endif()
endif()
