cmake_minimum_required(VERSION 3.16)
project(transcoder VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(PkgConfig REQUIRED)

# Find FFmpeg components
pkg_check_modules(AVFORMAT QUIET libavformat)
pkg_check_modules(AVCODEC QUIET libavcodec)
pkg_check_modules(AVUTIL QUIET libavutil)
pkg_check_modules(SWSCALE QUIET libswscale)
pkg_check_modules(AVFILTER QUIET libavfilter)

# Check if all FFmpeg components are found
if(AVFORMAT_FOUND AND AVCODEC_FOUND AND AVUTIL_FOUND AND SWSCALE_FOUND AND AVFILTER_FOUND)
    set(FFMPEG_LIBRARIES_FOUND TRUE)
    message(STATUS "Found all FFmpeg libraries")
else()
    set(FFMPEG_LIBRARIES_FOUND FALSE)
    message(WARNING "FFmpeg libraries not found - will use external binary fallback")
endif()

# Find nlohmann/json for JSON output
find_package(nlohmann_json QUIET)
if(NOT nlohmann_json_FOUND)
    # Try to find it via pkg-config
    pkg_check_modules(NLOHMANN_JSON QUIET nlohmann_json)
    if(NOT NLOHMANN_JSON_FOUND)
        message(STATUS "nlohmann/json not found - using header-only fallback")
    endif()
endif()

# Create main executable
add_executable(transcoder
    src/main.cpp
    src/transcoder.cpp
    src/quality_metrics.cpp
    src/json_reporter.cpp
)

target_include_directories(transcoder PRIVATE
    src/
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Configure preprocessor definitions
if(FFMPEG_LIBRARIES_FOUND)
    target_compile_definitions(transcoder PRIVATE HAVE_FFMPEG_LIBS=1)
    target_include_directories(transcoder PRIVATE 
        ${AVFORMAT_INCLUDE_DIRS}
        ${AVCODEC_INCLUDE_DIRS} 
        ${AVUTIL_INCLUDE_DIRS}
        ${SWSCALE_INCLUDE_DIRS}
        ${AVFILTER_INCLUDE_DIRS}
    )
    target_link_libraries(transcoder 
        ${AVFORMAT_LIBRARIES}
        ${AVCODEC_LIBRARIES}
        ${AVUTIL_LIBRARIES}
        ${SWSCALE_LIBRARIES}
        ${AVFILTER_LIBRARIES}
    )
    target_link_directories(transcoder PRIVATE
        ${AVFORMAT_LIBRARY_DIRS}
        ${AVCODEC_LIBRARY_DIRS}
        ${AVUTIL_LIBRARY_DIRS}
        ${SWSCALE_LIBRARY_DIRS}
        ${AVFILTER_LIBRARY_DIRS}
    )
endif()

# Add JSON library if found
if(nlohmann_json_FOUND)
    target_link_libraries(transcoder nlohmann_json::nlohmann_json)
    target_compile_definitions(transcoder PRIVATE HAVE_NLOHMANN_JSON=1)
elseif(NLOHMANN_JSON_FOUND)
    target_include_directories(transcoder PRIVATE ${NLOHMANN_JSON_INCLUDE_DIRS})
    target_compile_definitions(transcoder PRIVATE HAVE_NLOHMANN_JSON=1)
endif()

# Compiler-specific options
target_compile_options(transcoder PRIVATE
    $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -O2>
    $<$<CXX_COMPILER_ID:Clang>:-Wall -Wextra -O2>
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /O2>
)

# Installation
install(TARGETS transcoder 
    RUNTIME DESTINATION bin
)

# Testing
enable_testing()
add_test(NAME smoke_test 
    COMMAND transcoder --help
) 