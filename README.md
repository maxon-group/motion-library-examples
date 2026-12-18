![maxon](./documentation/images/logo.svg)

# Motion Helper

**A C++ example for the maxon Motion Library: connect to an ESCON2 and run a motor in Profile Velocity Mode.**

The Motion Helper is two small C++17 classes, `MotionDeviceBase` and `MotionDevicePVM`, that wrap
the C functions of the maxon *Motion Library* (`VCS2_*`) into a device object with a clear
sequence: connect, select the operation mode, set the parameters, enable the power stage, command
a velocity. The example program in `examples/profile_velocity_mode/` shows this sequence end to
end and is meant to be copied as the starting point for your own program.

**Scope of this version:** ESCON2 over USB, Profile Velocity Mode (PVM), Windows, Visual Studio
2022 or 2026. Other operation modes and interfaces are not included; `MotionObjects.h` explains how
to add objects for them.

- [**Getting Started**](./documentation/getting-started.md) - installing the Motion Library and
  Visual Studio, and using the Motion Helper in your own CMake project.
- [**Examples**](./documentation/examples.md) - building the examples with Visual Studio, Visual
  Studio Code or the command line.
- [**Example: Profile Velocity Mode**](./examples/profile_velocity_mode/README.md) - what the
  example does, the device state machine in one minute, and what to do when something goes wrong.

## Quickstart (run the PVM example)

> [!WARNING]
> Running the example turns the motor shaft. Read the safety notes in the
> [example's README](./examples/profile_velocity_mode/README.md) first.

1. Clone this repository into `C:\dev\motion_helper\`:

   ```bat
   git clone https://github.com/maxon-Group/motion-library-examples.git C:\dev\motion_helper
   ```

2. Open an **x64 Native Tools Command Prompt for VS 2022** (or 2026) from the Start menu. It puts
   `cmake`, `ninja` and the 64-bit compiler `cl.exe` on the PATH. A plain shell does not work with
   the presets, and neither does the default Developer PowerShell or Developer Command Prompt,
   because they set up the 32-bit compiler.
3. Configure, build and run:

   ```bat
   cd C:\dev\motion_helper
   cmake --preset x64-release
   cmake --build build\x64-release
   build\x64-release\examples\profile_velocity_mode\example_pvm.exe
   ```

Requires an ESCON2 connected over USB, the Motion Library installed (see
[Getting Started](./documentation/getting-started.md)), and motor and sensor parameters already
configured with Motion Studio. Motion Studio must be closed while the example runs, because it
holds the USB port. The build copies `MotionCmd64.dll` next to the `.exe`; the executable does not
run without it.

If the configure step fails because CMake cannot find Ninja or the compiler (for example
`CMake was unable to find a build program corresponding to "Ninja"`), you are not in a Native Tools
Command Prompt. If it fails with "The compiler on PATH targets 32-bit, but this preset expects
64-bit", the shell sets up the wrong compiler. In both cases, delete the `build\` folder before
retrying: the failed run leaves a cache behind that later runs would reuse.

## Contents of this repository

| Path | What it is |
|---|---|
| `source/` | The Motion Helper: `MotionDeviceBase`, `MotionDevicePVM`, the object dictionary, the error type |
| `examples/profile_velocity_mode/` | The PVM example: `main.cpp`, its `CMakeLists.txt`, its README |
| `motion_helper.cmake` | CMake module that finds the Motion Library and defines the targets `maxon_MotionLibrary` and `maxon_MotionHelper` |
| `CMakeLists.txt`, `CMakePresets.json` | Top-level project that builds all examples; the four presets |
| `documentation/` | Getting Started and the build instructions |

## License

This example is licensed under the [BSD 3-Clause License](./LICENSE). You may use, modify and
redistribute it under the conditions stated there.

The maxon Motion Library itself is not part of this repository. It is installed with Motion Studio
and is subject to the maxon End User License Agreement (EULA) supplied with it.

maxon and the maxon logo are trademarks of maxon. The BSD 3-Clause License does not grant any
rights to these trademarks.

Copyright (c) 2026 maxon international ag

## Support

For questions about this example, contact support@maxongroup.com. To report a security vulnerability, follow [SECURITY.md](SECURITY.md).
