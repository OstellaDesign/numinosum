cmake_minimum_required(VERSION 3.21)
project(Numinosum LANGUAGES CXX C)

include("${CMAKE_CURRENT_SOURCE_DIR}/../../CORE/cmake/armistice_source_config.cmake")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(NUMINOSUM_STATIC "Build with static Qt6" OFF)

if(NUMINOSUM_STATIC)
    armistice_select_qt(TRUE)
    set(QT_SKIP_AUTO_PLUGIN_INCLUSION TRUE)
else()
    armistice_select_qt(FALSE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets OpenGL OpenGLWidgets)
armistice_capture_qt_prefix()
include(CTest)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../CORE ${CMAKE_BINARY_DIR}/armistice_core)

set(NUMINOSUM_SOURCES
    src/main.cpp tests/studio_exercise.cpp
    "${ARMISTICE_C_ROOT}/src/core/armistice_io.c"
    src/architectus_studio.cpp src/studio_controls.cpp src/workspace.cpp src/studio_tools.cpp src/observatory.cpp src/cinema.cpp src/opificium.cpp
    src/numinosum_canvas.cpp
    src/numinosum_engine.cpp src/sculpture.cpp src/equation.cpp src/genesis.cpp
    src/numinosum_worker.cpp
)

include(${CMAKE_CURRENT_SOURCE_DIR}/../../CORE/cmake/armistice_app_icon.cmake)
armistice_app_icon(numinosum NUMINOSUM_RC)
add_executable(numinosum WIN32 ${NUMINOSUM_SOURCES} ${NUMINOSUM_RC})

target_include_directories(numinosum PRIVATE
    src
    ${CMAKE_CURRENT_SOURCE_DIR}/../../CORE/include
)

if(NUMINOSUM_STATIC)
    target_compile_definitions(numinosum PRIVATE QT_STATICPLUGIN)
    target_link_libraries(numinosum PRIVATE
        armistice_core armistice_engine
        Qt6::OpenGL Qt6::OpenGLWidgets
        opengl32 glu32 dwmapi
    )
    set_property(TARGET numinosum PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
    set_property(TARGET armistice_core PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
    set_property(TARGET armistice_engine PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")

    set(QTS "${ARMISTICE_QT_ROOT}")
    target_link_options(numinosum PRIVATE
        /WHOLEARCHIVE:${QTS}/plugins/platforms/qwindows.lib
        /WHOLEARCHIVE:${QTS}/plugins/styles/qmodernwindowsstyle.lib
        /WHOLEARCHIVE:${QTS}/plugins/imageformats/qico.lib
    )
    target_link_libraries(numinosum PRIVATE
        ${QTS}/plugins/platforms/qwindows.lib
        ${QTS}/plugins/styles/qmodernwindowsstyle.lib
        ${QTS}/plugins/imageformats/qico.lib
        ${QTS}/lib/Qt6BundledFreetype.lib
        ${QTS}/lib/Qt6BundledHarfbuzz.lib
        ${QTS}/lib/Qt6BundledLibpng.lib
        ${QTS}/lib/Qt6BundledZLIB.lib
        ${QTS}/lib/Qt6BundledPcre2.lib
        winspool uxtheme imm32 winmm d3d11 dxgi dxguid dwrite mscms
        uiautomationcore shcore shlwapi setupapi d3d9 wtsapi32
    )
else()
    target_link_libraries(numinosum PRIVATE
        armistice_core armistice_engine
        Qt6::OpenGL Qt6::OpenGLWidgets
        opengl32 glu32 dwmapi
    )
endif()

target_compile_definitions(numinosum PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_compile_options(numinosum PRIVATE
    /Zc:__cplusplus /permissive- /W3 /utf-8 /O2 /fp:precise
)

if(BUILD_TESTING)
    add_executable(numinosum_worker_tests
        tests/numinosum_worker_test.cpp
        src/numinosum_engine.cpp src/sculpture.cpp src/equation.cpp src/genesis.cpp
        src/numinosum_worker.cpp)
    target_include_directories(numinosum_worker_tests PRIVATE src)
    target_link_libraries(numinosum_worker_tests PRIVATE Qt6::Core)
    target_compile_definitions(numinosum_worker_tests PRIVATE NOMINMAX)
    target_compile_options(numinosum_worker_tests PRIVATE
        /Zc:__cplusplus /permissive- /W3 /utf-8 /O2)
    if(NUMINOSUM_STATIC)
        set_property(TARGET numinosum_worker_tests PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded")
    endif()
    add_test(NAME numinosum.worker_lifecycle
             COMMAND numinosum_worker_tests)
    set_tests_properties(numinosum.worker_lifecycle PROPERTIES TIMEOUT 20
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
endif()
# NOTE: OpenMP intentionally disabled. /openmp:llvm would link libomp140.x86_64.dll
# and break onefile distribution. Numinosum has no OpenMP pragmas; flag was dead.
