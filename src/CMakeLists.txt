cmake_minimum_required(VERSION 3.13)



################################################################################
## LIBRARY-PROJECT
## name and version
################################################################################
project(Frame VERSION 5.1.2 LANGUAGES CXX)



################################################################################
## SETTINGS
## basic project settings before use
################################################################################
set(CMAKE_INCLUDE_CURRENT_DIR ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Enabling export of all symbols to create a dynamic library
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# creating output directory architecture in accordance with GNU guidelines
set(BINARY_DIR "${CMAKE_BINARY_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${BINARY_DIR}/lib")
file (GLOB_RECURSE IN_FILES ${CMAKE_CURRENT_SOURCE_DIR}/*.h.in)
configure_file(${IN_FILES} ${CMAKE_CURRENT_SOURCE_DIR}/${PROJECT_NAME}Version.h)



################################################################################
## TARGET
## create target and add include path
################################################################################
# create glob files for *.h, *.cpp
file (GLOB_RECURSE H_FILES   ${CMAKE_CURRENT_SOURCE_DIR}/*.h)
file (GLOB_RECURSE CPP_FILES ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
# concatenate the results (glob files) to variable
set  (SOURCES ${CPP_FILES} ${H_FILES})
# create lib from src
if (NOT TARGET ${PROJECT_NAME})
    add_library(${PROJECT_NAME} ${SOURCES})
endif()
target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})



################################################################################
## COMPILER OPTIONS
## hardening of the library code
################################################################################
include(CheckCXXCompilerFlag)
include(CMakePushCheckState)
if (MSVC)
    # Security checks, stack cookies and control flow guard
    target_compile_options(${PROJECT_NAME} PRIVATE /sdl /GS /guard:cf)
    # ASLR, DEP and control flow guard for a dynamic library
    target_link_options(${PROJECT_NAME} PRIVATE /DYNAMICBASE /NXCOMPAT /guard:cf)
else()
    if (NOT WIN32)
        # Stack protector and hardened libc calls (optimized builds only)
        target_compile_options(${PROJECT_NAME} PRIVATE -fstack-protector-strong
            "$<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>,$<CONFIG:MinSizeRel>>:-U_FORTIFY_SOURCE;-D_FORTIFY_SOURCE=2>")
        # Stack clash protection and control flow protection (x86 CET or ARM
        # pointer authentication and branch target identification), if the
        # compiler supports them for the target
        set(HARDENING_FLAGS -fstack-clash-protection -fcf-protection=full)
        if (CMAKE_SYSTEM_PROCESSOR MATCHES "^([Aa][Aa][Rr][Cc][Hh]64|[Aa][Rr][Mm])")
            # Clang on x86 accepts this option in the check but warns on every use
            list(APPEND HARDENING_FLAGS -mbranch-protection=standard)
        endif()
        # The check uses -Werror: a flag which the compiler accepts but does
        # not use for the target (a warning on every use, for example Clang 15
        # and -fstack-clash-protection on AArch64) is left out. The results
        # are cached under names of this project: other projects check the
        # same flags without -Werror.
        foreach (FLAG ${HARDENING_FLAGS})
            string(MAKE_C_IDENTIFIER "FRAME_HAS${FLAG}" FLAG_VAR)
            cmake_push_check_state()
            set(CMAKE_REQUIRED_FLAGS -Werror)
            check_cxx_compiler_flag(${FLAG} ${FLAG_VAR})
            cmake_pop_check_state()
            if (${FLAG_VAR})
                target_compile_options(${PROJECT_NAME} PRIVATE ${FLAG})
            endif()
        endforeach()
    endif()
    if (UNIX AND NOT APPLE)
        # Full RELRO and non-executable stack for a dynamic library
        target_link_options(${PROJECT_NAME} PRIVATE -Wl,-z,relro,-z,now,-z,noexecstack)
    endif()
endif()
