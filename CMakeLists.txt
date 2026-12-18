# SPDX-FileCopyrightText: 2026 maxon international ag
# SPDX-License-Identifier: BSD-3-Clause
# Licensed under the BSD 3-Clause License, see LICENSE.

# CMakePresets.json uses schema version 3, which requires CMake 3.21.
cmake_minimum_required(VERSION 3.21)


# --------------------------- Project Configuration -------------------------- #
project(MotionHelper LANGUAGES CXX RC)
message(STATUS "This CMakeLists.txt builds all examples located in the './examples/' folder.")

add_subdirectory(./examples/profile_velocity_mode)
