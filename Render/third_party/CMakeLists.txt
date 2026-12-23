# Isolate third-party MPEG-1/MP2 decoder (pl_mpeg) with optimizations enabled even in Debug builds
# so 1080p video playback remains effortlessly real-time during development across Windows/macOS/Linux.
if(MSVC)
    string(REGEX REPLACE "/RTC[1su]?" "" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REGEX REPLACE "/Od" "/O2" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REGEX REPLACE "/Ob0" "/Ob2" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
endif()

add_library(pl_mpeg STATIC pl_mpeg_impl.c pl_mpeg.h)
target_include_directories(pl_mpeg PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>)

if(MSVC)
    target_compile_options(pl_mpeg PRIVATE /W0)
else()
    target_compile_options(pl_mpeg PRIVATE -O2 -w)
endif()
