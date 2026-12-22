# PROJECT(lzham)
cmake_minimum_required(VERSION 3.16)
option(BUILD_X64 "build 64-bit" ON)
option(BUILD_SHARED_LIBS "build shared/static libs" ON)

if(MSVC)
	set(WARNING_FLAGS "-Wall /W4")
	set(DEBUG_FLAGS "/Zi")
	set(RELEASE_FLAGS "/O2 /Oy")
else()	
	set(WARNING_FLAGS "-Wall -Wextra")
	set(DEBUG_FLAGS "-g")
	set(RELEASE_FLAGS "-O3 -fomit-frame-pointer")
	#GCC only: clang warned that it does not support it
	if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
		set(RELEASE_FLAGS "${RELEASE_FLAGS} -fexpensive-optimizations")
	endif()
endif()

add_subdirectory(lzhamdecomp)
add_subdirectory(lzhamcomp)
add_subdirectory(lzhamdll)
#add_subdirectory(lzhamtest)

install(FILES include/lzham_dynamic_lib.h
              include/lzham_exports.inc
              include/lzham.h
              include/lzham_static_lib.h
              include/zlib.h
              DESTINATION include)
