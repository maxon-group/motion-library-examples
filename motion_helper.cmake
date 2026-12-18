# SPDX-FileCopyrightText: 2026 maxon international ag
# SPDX-License-Identifier: BSD-3-Clause
# Licensed under the BSD 3-Clause License, see LICENSE.

# motion_helper.cmake loads up all the required files and exposes two libraries
# and one function:
# - maxon_MotionLibrary: the Motion Library itself (imported DLL)
# - maxon_MotionHelper: the wrapper classes of this repository
# - maxon_copy_motion_library_dll(<target>): puts the DLL next to your executable
#
# Usage in a consuming CMakeLists.txt. The include() may come before or after
# add_executable(); the two lines that name the target come after it.
#
#     include("path/to/motion_helper.cmake")
#     add_executable(my_app main.cpp)
#     target_link_libraries(my_app PRIVATE maxon_MotionHelper)
#     maxon_copy_motion_library_dll(my_app)
#
# If the Motion Library is not installed in its default location, set
# MOTION_LIBRARY_PATH (CMake or environment variable) to the 'Motion Library' folder
# before the include(). If it is not installed at all, this module downloads it into
# the build directory; MAXON_MOTION_LIBRARY_DOWNLOAD (AUTO, ALWAYS, NEVER) controls that.

# Including this file more than once in a build is harmless: the second include is a no-op.
include_guard(GLOBAL)

# The Motion Library is Windows-only.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Windows")
    message(FATAL_ERROR "[motion_helper] Operating system '${CMAKE_SYSTEM_NAME}' is not supported; this module requires Windows.")
endif()

# The presets set MAXON_EXPECTED_POINTER_SIZE. With the Ninja generator the compiler
# on PATH decides the bitness, so an x86 preset run from an x64 prompt would silently
# produce a 64-bit build.
if(DEFINED MAXON_EXPECTED_POINTER_SIZE AND NOT CMAKE_SIZEOF_VOID_P EQUAL MAXON_EXPECTED_POINTER_SIZE)
    math(EXPR _maxon_actual_bits "${CMAKE_SIZEOF_VOID_P} * 8")
    math(EXPR _maxon_expected_bits "${MAXON_EXPECTED_POINTER_SIZE} * 8")
    message(FATAL_ERROR "[motion_helper] The compiler on PATH targets ${_maxon_actual_bits}-bit, but this preset expects "
                        "${_maxon_expected_bits}-bit. Open the matching 'Native Tools Command Prompt for VS' and delete the build directory.")
endif()

# Where the Motion Library comes from. Priority:
# 1. CMake variable MOTION_LIBRARY_PATH  (e.g. -DMOTION_LIBRARY_PATH=...)
# 2. Environment variable MOTION_LIBRARY_PATH
# 3. The default installation location of the Motion Studio installer
# 4. A download of the release asset named below, into the build directory
# The path of 1 to 3 must point at the 'Motion Library' folder, which contains the
# 'Windows Motion Library' subfolder. A path that is set but wrong is an error, not
# a fallback.
#
# MAXON_MOTION_LIBRARY_DOWNLOAD controls step 4:
#   AUTO    (default) download only if steps 1 to 3 find nothing
#   ALWAYS  download even if the library is installed - builds against exactly the
#           version this repository was tested with
#   NEVER   never download; a missing library is an error
set(_maxon_default_motion_library_path "C:/Program Files (x86)/maxon/Motor and Motion Control/Software/Motion Library")

# The Motion Library version this repository was tested with. URL and checksum belong
# together: when the zip changes, both change. Both can be overridden with
# -DMAXON_MOTION_LIBRARY_URL=... and -DMAXON_MOTION_LIBRARY_SHA256=..., for example to
# use a copy of the zip on a file server (file:///...) where github.com is not reachable.
set(_maxon_motion_library_url "https://github.com/maxon-Group/motion-library-examples/releases/download/v1.0.0/WindowsMotionLibrary-1.2.1.0.zip")
set(_maxon_motion_library_sha256 "9b70fdea63cb85f0d08c89fdd3ce57b075d3fce5b9a95bedec64b87e4a2c1958")

if(DEFINED MAXON_MOTION_LIBRARY_URL)
    set(_maxon_motion_library_url "${MAXON_MOTION_LIBRARY_URL}")
endif()
if(DEFINED MAXON_MOTION_LIBRARY_SHA256)
    string(TOLOWER "${MAXON_MOTION_LIBRARY_SHA256}" _maxon_motion_library_sha256)
endif()

set(_maxon_download_mode "AUTO")
if(DEFINED MAXON_MOTION_LIBRARY_DOWNLOAD)
    string(TOUPPER "${MAXON_MOTION_LIBRARY_DOWNLOAD}" _maxon_download_mode)
endif()
if(NOT _maxon_download_mode MATCHES "^(AUTO|ALWAYS|NEVER)$")
    message(FATAL_ERROR "[motion_helper] MAXON_MOTION_LIBRARY_DOWNLOAD is '${MAXON_MOTION_LIBRARY_DOWNLOAD}'; it must be AUTO, ALWAYS or NEVER.")
endif()

set(_maxon_use_download FALSE)

if(_maxon_download_mode STREQUAL "ALWAYS")
    set(_maxon_use_download TRUE)
    if(DEFINED MOTION_LIBRARY_PATH OR DEFINED ENV{MOTION_LIBRARY_PATH})
        message(STATUS "[motion_helper] MAXON_MOTION_LIBRARY_DOWNLOAD=ALWAYS: MOTION_LIBRARY_PATH is ignored")
    endif()
elseif(DEFINED MOTION_LIBRARY_PATH)
    if(NOT IS_DIRECTORY "${MOTION_LIBRARY_PATH}")
        message(FATAL_ERROR "[motion_helper] MOTION_LIBRARY_PATH '${MOTION_LIBRARY_PATH}' is not a directory.")
    endif()
    message(STATUS "[motion_helper] Using MOTION_LIBRARY_PATH set in the CMake project")
elseif(DEFINED ENV{MOTION_LIBRARY_PATH})
    if(NOT IS_DIRECTORY "$ENV{MOTION_LIBRARY_PATH}")
        message(FATAL_ERROR "[motion_helper] Environment variable MOTION_LIBRARY_PATH '$ENV{MOTION_LIBRARY_PATH}' is not a directory.")
    endif()
    message(STATUS "[motion_helper] Using MOTION_LIBRARY_PATH from the environment")
    set(MOTION_LIBRARY_PATH "$ENV{MOTION_LIBRARY_PATH}")
elseif(IS_DIRECTORY "${_maxon_default_motion_library_path}")
    set(MOTION_LIBRARY_PATH "${_maxon_default_motion_library_path}")
elseif(_maxon_download_mode STREQUAL "AUTO")
    set(_maxon_use_download TRUE)
else()
    message(FATAL_ERROR "[motion_helper] Motion Library not found at '${_maxon_default_motion_library_path}'. "
                        "Install it with the Motion Studio installer, set MOTION_LIBRARY_PATH to the 'Motion Library' folder, "
                        "or allow the download with -DMAXON_MOTION_LIBRARY_DOWNLOAD=AUTO.")
endif()

if(_maxon_use_download)
    # The zip is kept in the build directory, so every build directory downloads it
    # once. The folder name carries the start of the checksum: a new library version
    # is unpacked next to the old one instead of into it.
    string(SUBSTRING "${_maxon_motion_library_sha256}" 0 12 _maxon_short_hash)
    get_filename_component(_maxon_zip_name "${_maxon_motion_library_url}" NAME)
    set(_maxon_download_dir "${CMAKE_BINARY_DIR}/_maxon_motion_library")
    set(_maxon_zip "${_maxon_download_dir}/${_maxon_zip_name}")
    set(_maxon_extract_dir "${_maxon_download_dir}/${_maxon_short_hash}")

    if(EXISTS "${_maxon_extract_dir}/Win_MotionCmd.h")
        message(STATUS "[motion_helper] Using the Motion Library downloaded earlier")
    else()
        message(STATUS "[motion_helper] Downloading the Motion Library from '${_maxon_motion_library_url}'")

        file(DOWNLOAD "${_maxon_motion_library_url}" "${_maxon_zip}" STATUS _maxon_download_status TLS_VERIFY ON)
        list(GET _maxon_download_status 0 _maxon_download_code)
        list(GET _maxon_download_status 1 _maxon_download_text)

        if(NOT _maxon_download_code EQUAL 0)
            file(REMOVE "${_maxon_zip}")
            message(FATAL_ERROR "[motion_helper] Download of the Motion Library failed: ${_maxon_download_text} (${_maxon_download_code}).\n"
                                "URL: ${_maxon_motion_library_url}\n"
                                "Either install the Motion Library with the Motion Studio installer, or download the zip "
                                "by hand and pass it with -DMAXON_MOTION_LIBRARY_URL=file:///<path to the zip>.")
        endif()

        file(SHA256 "${_maxon_zip}" _maxon_actual_sha256)
        if(NOT _maxon_actual_sha256 STREQUAL _maxon_motion_library_sha256)
            file(REMOVE "${_maxon_zip}")
            message(FATAL_ERROR "[motion_helper] The downloaded Motion Library does not have the expected checksum.\n"
                                "URL:      ${_maxon_motion_library_url}\n"
                                "expected: ${_maxon_motion_library_sha256}\n"
                                "actual:   ${_maxon_actual_sha256}\n"
                                "The file was deleted and is not used.")
        endif()

        file(ARCHIVE_EXTRACT INPUT "${_maxon_zip}" DESTINATION "${_maxon_extract_dir}")
    endif()

    # The zip holds the 32- and 64-bit files side by side in one folder.
    set(_maxon_motion_library_dir_32 "${_maxon_extract_dir}")
    set(_maxon_motion_library_dir_64 "${_maxon_extract_dir}")
else()
    if(NOT EXISTS "${MOTION_LIBRARY_PATH}/Windows Motion Library/")
        message(FATAL_ERROR "[motion_helper] '${MOTION_LIBRARY_PATH}' has no 'Windows Motion Library' subfolder. "
                            "MOTION_LIBRARY_PATH must point at the 'Motion Library' folder, not at 'Windows Motion Library' itself.")
    endif()

    set(_maxon_motion_library_dir_32 "${MOTION_LIBRARY_PATH}/Windows Motion Library/32-Bit")
    set(_maxon_motion_library_dir_64 "${MOTION_LIBRARY_PATH}/Windows Motion Library/64-Bit")
endif()

# The Motion Library ships 32- and 64-bit files; CMAKE_SIZEOF_VOID_P tells which the
# compiler produces (4 = 32-bit, 8 = 64-bit).
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(STATUS "[motion_helper] Using the 64-bit Motion Library")
    set(_maxon_motion_library_dir "${_maxon_motion_library_dir_64}")
    set(_maxon_motion_library_dll "${_maxon_motion_library_dir}/MotionCmd64.dll")
    set(_maxon_motion_library_lib "${_maxon_motion_library_dir}/MotionCmd64.lib")
elseif(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(STATUS "[motion_helper] Using the 32-bit Motion Library")
    set(_maxon_motion_library_dir "${_maxon_motion_library_dir_32}")
    set(_maxon_motion_library_dll "${_maxon_motion_library_dir}/MotionCmd.dll")
    set(_maxon_motion_library_lib "${_maxon_motion_library_dir}/MotionCmd.lib")
else()
    message(FATAL_ERROR "[motion_helper] Target is neither 32-bit nor 64-bit (CMAKE_SIZEOF_VOID_P = '${CMAKE_SIZEOF_VOID_P}')")
endif()

foreach(_maxon_file IN ITEMS "${_maxon_motion_library_dll}" "${_maxon_motion_library_lib}" "${_maxon_motion_library_dir}/Win_MotionCmd.h")
    if(NOT EXISTS "${_maxon_file}")
        message(FATAL_ERROR "[motion_helper] File '${_maxon_file}' not found. Check that the Motion Library is complete.")
    endif()
endforeach()

message(STATUS "[motion_helper] Motion Library: '${_maxon_motion_library_dir}'")

# GLOBAL: imported targets are otherwise only visible in the directory that creates them.
add_library(maxon_MotionLibrary SHARED IMPORTED GLOBAL)
set_target_properties(maxon_MotionLibrary PROPERTIES
    IMPORTED_IMPLIB "${_maxon_motion_library_lib}"
    IMPORTED_LOCATION "${_maxon_motion_library_dll}"
    INTERFACE_INCLUDE_DIRECTORIES "${_maxon_motion_library_dir}"
)

# The DLL is not found on PATH at runtime, so it has to sit next to the executable.
# Call this once for every executable that links maxon_MotionHelper.
function(maxon_copy_motion_library_dll TARGET_NAME)
    if(NOT TARGET "${TARGET_NAME}")
        message(FATAL_ERROR "[motion_helper] maxon_copy_motion_library_dll: '${TARGET_NAME}' is not a target. "
                            "Pass the name given to add_executable(), and call this after it.")
    endif()

    add_custom_command(TARGET "${TARGET_NAME}" POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:maxon_MotionLibrary>
            $<TARGET_FILE_DIR:${TARGET_NAME}>
        VERBATIM
    )
endfunction()

# ---------------------------------------------------------------------------- #
#                                 Motion Helper                                #
# ---------------------------------------------------------------------------- #

# The sources live next to this file. The headers are listed so that IDEs show them
# as part of the target; CMake does not compile them.
set(_maxon_motion_helper_source_dir "${CMAKE_CURRENT_LIST_DIR}/source")

add_library(maxon_MotionHelper
    "${_maxon_motion_helper_source_dir}/MotionDeviceBase.cpp"
    "${_maxon_motion_helper_source_dir}/MotionDeviceBase.h"
    "${_maxon_motion_helper_source_dir}/MotionDevicePVM.cpp"
    "${_maxon_motion_helper_source_dir}/MotionDevicePVM.h"
    "${_maxon_motion_helper_source_dir}/MotionLibraryError.h"
    "${_maxon_motion_helper_source_dir}/MotionObjects.h"
)

# PUBLIC: the wrapper's headers include Win_MotionCmd.h, so every consumer needs
# the Motion Library's include directory and import library as well.
target_link_libraries(maxon_MotionHelper PUBLIC
    maxon_MotionLibrary
)

target_include_directories(maxon_MotionHelper PUBLIC
    "${_maxon_motion_helper_source_dir}"
)

# MotionDeviceBase.h includes <Windows.h>, which defines min/max as macros and
# breaks std::min/std::max. NOMINMAX is PUBLIC so every consumer gets it too.
target_compile_definitions(maxon_MotionHelper PUBLIC
    NOMINMAX
)

target_compile_features(maxon_MotionHelper PUBLIC cxx_std_17)

# The whole error path of this library is throw/catch. MSVC needs /EHsc for correct
# unwind semantics (destructors run while unwinding). PUBLIC so consumers get it too.
target_compile_options(maxon_MotionHelper PUBLIC
    $<$<CXX_COMPILER_ID:MSVC>:/EHsc>
)

# Warning level for this library's own sources only; consumers choose theirs.
target_compile_options(maxon_MotionHelper PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)

# Leave nothing behind in the including project's scope except the targets and
# the function.
unset(_maxon_default_motion_library_path)
unset(_maxon_motion_library_url)
unset(_maxon_motion_library_sha256)
unset(_maxon_download_mode)
unset(_maxon_use_download)
unset(_maxon_short_hash)
unset(_maxon_zip_name)
unset(_maxon_download_dir)
unset(_maxon_zip)
unset(_maxon_extract_dir)
unset(_maxon_download_status)
unset(_maxon_download_code)
unset(_maxon_download_text)
unset(_maxon_actual_sha256)
unset(_maxon_motion_library_dir_32)
unset(_maxon_motion_library_dir_64)
unset(_maxon_motion_library_dir)
unset(_maxon_motion_library_dll)
unset(_maxon_motion_library_lib)
unset(_maxon_motion_helper_source_dir)
unset(_maxon_file)
unset(_maxon_actual_bits)
unset(_maxon_expected_bits)

