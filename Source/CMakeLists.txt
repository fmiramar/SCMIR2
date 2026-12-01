cmake_minimum_required(VERSION 3.15...4.0)

# On macOS, default to building Universal Binaries (arm64 + x86_64) unless caller specified CMAKE_OSX_ARCHITECTURES
if(APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures for macOS")
endif()

# Link MSVC runtime statically on Windows so prebuilt .exe binaries work on clean Windows installs without VC++ Redistributable
if(MSVC AND NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

project(SCMIR2Executables VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
    add_compile_options(/W3 /EHsc /O2)
else()
    add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

add_executable(noveltycurve noveltycurve/noveltycurve.cpp)
add_executable(similaritymatrix similaritymatrix/similarity.cpp)
add_executable(gmm gmm/main.cpp)
add_executable(hmm hmm/main.cpp hmm/dhmm.cpp)
add_executable(NeuralNet NeuralNet/main.cpp NeuralNet/ffnet.cpp)

set(SCMIR_TARGETS noveltycurve similaritymatrix gmm hmm NeuralNet)

# Determine platform subdirectory matching SCMIR.platformExecSubdir in SuperCollider
if(NOT DEFINED SCMIR_PLATFORM_DIR)
    if(APPLE)
        set(SCMIR_PLATFORM_DIR "macos")
    elseif(WIN32)
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|arm64|aarch64")
            set(SCMIR_PLATFORM_DIR "windows-arm64")
        else()
            set(SCMIR_PLATFORM_DIR "windows-x64")
        endif()
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
            set(SCMIR_PLATFORM_DIR "linux-aarch64")
        elseif(CMAKE_SYSTEM_PROCESSOR MATCHES "armv7|armhf")
            set(SCMIR_PLATFORM_DIR "linux-armv7l")
        else()
            set(SCMIR_PLATFORM_DIR "linux-x86_64")
        endif()
    else()
        string(TOLOWER "${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}" SCMIR_PLATFORM_DIR)
    endif()
endif()

set(SCMIR_EXEC_INSTALL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../scmirexec/${SCMIR_PLATFORM_DIR}")

install(TARGETS ${SCMIR_TARGETS}
    RUNTIME DESTINATION "${SCMIR_EXEC_INSTALL_DIR}"
)
