cmake_minimum_required(VERSION 3.20)
project(winshun_awake VERSION 0.1.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(awake_core STATIC
    src/core/AwakeController.cpp
    src/core/CommandParser.cpp
    src/core/DeadlinePolicy.cpp
    src/core/TimeUtil.cpp
)
target_include_directories(awake_core PUBLIC src third_party/winshun)
target_compile_definitions(awake_core PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)

if (MSVC)
    target_compile_options(awake_core PRIVATE /W4)
else()
    target_compile_options(awake_core PRIVATE -Wall -Wextra)
endif()

add_executable(awake
    src/main.cpp
    src/plugin/AwakePlugin.cpp
    src/plugin/PluginSettings.cpp
    src/plugin/ResultPresenter.cpp
    src/platform/AwakeRuntime.cpp
    src/platform/ExecutionStateBackend.cpp
    src/platform/SessionMonitor.cpp
    src/platform/WindowsClock.cpp
)
target_link_libraries(awake PRIVATE awake_core user32 wtsapi32)

if (MINGW)
    # 交付单个 exe：不依赖 libstdc++ / libgcc / winpthread 的 DLL。
    target_link_options(awake PRIVATE -static -static-libgcc -static-libstdc++)
endif()

include(CTest)
if (BUILD_TESTING)
    add_executable(awake_tests
        tests/core_tests.cpp
    )
    target_link_libraries(awake_tests PRIVATE awake_core)
    target_include_directories(awake_tests PRIVATE tests)
    if (MINGW)
        target_link_options(awake_tests PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    add_test(NAME core COMMAND awake_tests)

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if (Python3_Interpreter_FOUND)
        add_test(NAME protocol
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/protocol_test.py
                    $<TARGET_FILE:awake>)
    endif()
endif()
