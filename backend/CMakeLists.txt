cmake_minimum_required(VERSION 3.16)
project(spectrald CXX)

set(SPECTRAL_VERSION "1.0.0")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# ---------------------------------------------------------------------------
# nlohmann/json — fetched from GitHub if not found as a system package
# ---------------------------------------------------------------------------
find_package(nlohmann_json 3.2.0 QUIET)
if(NOT nlohmann_json_FOUND)
    message(STATUS "nlohmann_json not found system-wide — fetching via FetchContent")
    FetchContent_Declare(
        nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG        v3.11.3
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

# ---------------------------------------------------------------------------
# System library discovery
# ---------------------------------------------------------------------------
find_package(PkgConfig QUIET)

# SoapySDR — Fedora: sudo dnf install soapysdr-devel SoapyRTLSDR
#            macOS:  brew install soapysdr
find_package(SoapySDR QUIET)
if(NOT SoapySDR_FOUND AND PKG_CONFIG_FOUND)
    pkg_check_modules(SoapySDR QUIET SoapySDR)
endif()
if(SoapySDR_FOUND)
    message(STATUS "Found SoapySDR ${SoapySDR_VERSION}")
else()
    message(WARNING "SoapySDR not found — install soapysdr-devel to build spectrald")
endif()

# FFTW3 single-precision — Fedora: sudo dnf install fftw-devel
#                           macOS:  brew install fftw
if(PKG_CONFIG_FOUND)
    pkg_check_modules(FFTW3F QUIET fftw3f)
endif()
if(NOT FFTW3F_FOUND)
    find_library(FFTW3F_LIB fftw3f HINTS /opt/homebrew/lib /usr/local/lib)
    find_path(FFTW3F_INC fftw3.h HINTS /opt/homebrew/include /usr/local/include)
    if(FFTW3F_LIB AND FFTW3F_INC)
        set(FFTW3F_FOUND TRUE)
        set(FFTW3F_LIBRARIES ${FFTW3F_LIB})
        set(FFTW3F_INCLUDE_DIRS ${FFTW3F_INC})
    endif()
endif()
if(FFTW3F_FOUND)
    message(STATUS "Found fftw3f: ${FFTW3F_LIBRARIES}")
else()
    message(WARNING "fftw3f not found — install fftw-devel to build spectrald")
endif()

# libwebsockets — Fedora: sudo dnf install libwebsockets-devel
#                 macOS:  brew install libwebsockets
find_package(Libwebsockets QUIET)

# libcurl — Fedora: sudo dnf install libcurl-devel
#           macOS:  brew install curl  (or use system curl)
find_package(CURL REQUIRED)
if(CURL_FOUND)
    message(STATUS "Found libcurl ${CURL_VERSION_STRING}")
endif()
if(NOT Libwebsockets_FOUND AND PKG_CONFIG_FOUND)
    pkg_check_modules(LIBWEBSOCKETS QUIET libwebsockets)
endif()
if(Libwebsockets_FOUND OR LIBWEBSOCKETS_FOUND)
    message(STATUS "Found libwebsockets")
else()
    message(WARNING "libwebsockets not found — install libwebsockets-devel to build spectrald")
endif()

# ---------------------------------------------------------------------------
# Platform source selection
# ---------------------------------------------------------------------------
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(PLATFORM_SRC platform/platform_linux.cpp)
    message(STATUS "Platform: Linux")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(PLATFORM_SRC platform/platform_macos.cpp)
    message(STATUS "Platform: macOS")
else()
    message(WARNING "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
endif()

# ---------------------------------------------------------------------------
# Target
# ---------------------------------------------------------------------------
add_executable(spectrald
    src/main.cpp
    src/Config.cpp
    src/dsp/Spectrometer.cpp
    src/ws/WebSocketServer.cpp
    src/ai/AISidecarClient.cpp
    src/ai/AnomalyPoller.cpp
    src/ai/HintRequester.cpp
    ${PLATFORM_SRC}
)

target_compile_definitions(spectrald PRIVATE
    SPECTRAL_VERSION="${SPECTRAL_VERSION}"
)

# Build the Svelte frontend as part of the all target.
add_custom_target(frontend_build ALL
    COMMAND npm run build
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}/../frontend
    COMMENT "Building Svelte frontend..."
)
add_dependencies(spectrald frontend_build)

target_include_directories(spectrald PRIVATE
    include
    ${SoapySDR_INCLUDE_DIRS}
    ${FFTW3F_INCLUDE_DIRS}
    ${LIBWEBSOCKETS_INCLUDE_DIRS}
)
if(Libwebsockets_FOUND)
    target_include_directories(spectrald PRIVATE ${LIBWEBSOCKETS_INCLUDE_DIRS})
endif()

find_package(Threads REQUIRED)
target_link_libraries(spectrald PRIVATE
    Threads::Threads
    nlohmann_json::nlohmann_json
)

if(SoapySDR_FOUND)
    target_link_libraries(spectrald PRIVATE ${SoapySDR_LIBRARIES})
endif()
if(FFTW3F_FOUND)
    target_link_libraries(spectrald PRIVATE ${FFTW3F_LIBRARIES})
endif()
if(Libwebsockets_FOUND)
    target_link_libraries(spectrald PRIVATE websockets)
elseif(LIBWEBSOCKETS_FOUND)
    target_link_libraries(spectrald PRIVATE ${LIBWEBSOCKETS_LIBRARIES})
endif()

target_link_libraries(spectrald PRIVATE CURL::libcurl)
