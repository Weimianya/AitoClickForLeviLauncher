cmake_minimum_required(VERSION 3.22)

project(autoclick LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT ANDROID)
    message(FATAL_ERROR
            "autoclick is an Android native mod. Configure it with the Android NDK toolchain, "
            "for example with scripts/build.ps1.")
endif()

if(NOT CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR
            "autoclick 1.3 targets all Minecraft versions supported by the launcher (ARM64 only, version reset). "
            "Requested ABI: ${CMAKE_ANDROID_ARCH_ABI}")
endif()

# The public headers are vendored from LiteLDev/preloader-android; supporting
# headers are vendored from the upstream projects. This keeps the native build
# reproducible without fetching a moving branch.
set(AUTOCLICK_THIRD_PARTY "${CMAKE_CURRENT_SOURCE_DIR}/third_party")

add_library(autoclick SHARED
        src/autoclick/AutoclickMod.cpp
        src/autoclick/AttackBridge.cpp
        src/autoclick/Config.cpp
        )

target_include_directories(autoclick PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src"
        "${AUTOCLICK_THIRD_PARTY}/preloader-android/include"
        "${AUTOCLICK_THIRD_PARTY}/fmt/include"
        "${AUTOCLICK_THIRD_PARTY}/boost/include"
        "${AUTOCLICK_THIRD_PARTY}/magic_enum/include"
        "${AUTOCLICK_THIRD_PARTY}/nlohmann/include")

target_compile_definitions(autoclick PRIVATE FMT_HEADER_ONLY=1)
target_compile_options(autoclick PRIVATE
        $<$<COMPILE_LANG_AND_ID:CXX,Clang,GNU>:-Wall -Wextra -Wpedantic -fvisibility=hidden -fvisibility-inlines-hidden>)

# LeviLauncher already loads libpreloader.so before it opens native mods. Record
# that dependency so Android's linker resolves the pl:: API from the real
# preloader rather than requiring it to be globally exported. The tiny import
# stub is built only for linking and is not part of the .levipack.
if(NOT TARGET preloader)
    add_library(autoclick_preloader_import SHARED
            tools/preloader_import.cpp)
    target_include_directories(autoclick_preloader_import PRIVATE
            "${AUTOCLICK_THIRD_PARTY}/preloader-android/include"
            "${AUTOCLICK_THIRD_PARTY}/fmt/include"
            "${AUTOCLICK_THIRD_PARTY}/boost/include"
            "${AUTOCLICK_THIRD_PARTY}/magic_enum/include"
            "${AUTOCLICK_THIRD_PARTY}/nlohmann/include")
    target_compile_definitions(autoclick_preloader_import PRIVATE FMT_HEADER_ONLY=1)
    target_compile_options(autoclick_preloader_import PRIVATE
            $<$<COMPILE_LANG_AND_ID:CXX,Clang,GNU>:-fvisibility=hidden -fvisibility-inlines-hidden>)
    set_target_properties(autoclick_preloader_import PROPERTIES
            OUTPUT_NAME "preloader"
            PREFIX "lib"
            BUILD_RPATH "$ORIGIN")
    target_link_libraries(autoclick PRIVATE autoclick_preloader_import)
else()
    target_link_libraries(autoclick PRIVATE preloader)
endif()

target_link_options(autoclick PRIVATE "-Wl,-z,max-page-size=16384")

find_library(ANDROID_LOG_LIBRARY log REQUIRED)
target_link_libraries(autoclick PRIVATE "${ANDROID_LOG_LIBRARY}")

set_target_properties(autoclick PROPERTIES
        OUTPUT_NAME "autoclick"
        PREFIX "lib")

if(CMAKE_STRIP)
    add_custom_command(TARGET autoclick POST_BUILD
            COMMAND "${CMAKE_STRIP}" --strip-unneeded "$<TARGET_FILE:autoclick>"
            COMMENT "Stripping debug symbols from libautoclick.so"
            VERBATIM)
endif()
