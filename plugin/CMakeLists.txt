cmake_minimum_required(VERSION 3.25)

project(DualSubs VERSION 2.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Only the Anniversary Edition runtime (1.6.x / 1.7.x) for now.
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_SE OFF CACHE BOOL "" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "" FORCE)
set(SKSE_SUPPORT_XBYAK ON CACHE BOOL "" FORCE)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../deps/CommonLibSSE-NG CommonLibSSE EXCLUDE_FROM_ALL)
include(${CMAKE_CURRENT_SOURCE_DIR}/../deps/CommonLibSSE-NG/cmake/CommonLibSSE.cmake)

file(GLOB_RECURSE DUALSUBS_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)

add_commonlibsse_plugin(
	DualSubs
	NAME "DualSubs"
	AUTHOR "DualSubs"
	USE_ADDRESS_LIBRARY
	SOURCES ${DUALSUBS_SOURCES}
)

target_precompile_headers(DualSubs PRIVATE src/PCH.h)
target_include_directories(DualSubs PRIVATE src)

if(MSVC)
	target_compile_options(DualSubs PRIVATE /W4 /utf-8 /Zc:preprocessor /permissive-)
endif()
