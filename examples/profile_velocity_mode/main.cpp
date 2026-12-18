/**
 * @file        main.cpp
 * @brief       Runs an ESCON2 in Profile Velocity Mode, following the PVM sequence of
 *              the reference document "ESCON2 Application Notes".
 * @copyright   Copyright (c) 2026 maxon international ag
 * @license     BSD 3-Clause License, see LICENSE
 *              in the root folder of this repository.
 *              SPDX-License-Identifier: BSD-3-Clause
 *
 * Prerequisites: motor and sensor parameters have been preconfigured and loaded onto
 * the ESCON2 controller.
 *
 * @warning Running this example turns the motor shaft. Secure the motor before the
 *          first run and see the README of this example.
 */

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <thread>
#include <chrono>
#include <conio.h>

#include "MotionDevicePVM.h"

using namespace std::literals;

namespace
{
    constexpr uint32_t MAX_VELOCITY{ 4000 }; // 4000 rpm

    bool HandleKeyboardInput(MotionDevicePVM& Controller, int32_t& Velocity, bool& EnableQuickstop);
    bool TryRecoverFromFault(MotionDevicePVM& Controller);
}

int main()
{
    // Connection parameters for an ESCON2 on the first USB port; further ports are
    // "USB1", "USB2", ... If Connect() fails with "Opening port error", replace the
    // Connect() call below with escon2.ConnectUsingGUI() once: the dialog lists the
    // values that are valid on this PC.
    std::string deviceName{ "ESCON2" };
    std::string protocolStackName{ "MAXON SERIAL V2" };
    std::string interfaceName{ "USB" };
    std::string portName{ "USB0" };

    try
    {
        MotionDevicePVM escon2;

        escon2.Connect(deviceName, protocolStackName, interfaceName, portName);
        std::cout << "[LOG] ESCON2 connected!\n";

        if (!TryRecoverFromFault(escon2))
        {
            return EXIT_FAILURE;
        }

        /* --------------------- [Step A] Set Operation Mode -------------------- */
        escon2.SetModeOfOperation(OperationMode::PROFILE_VELOCITY_MODE);

        /* --------------------- [Step B] Set Parameter ----------------------- */
        uint32_t maxVelocity{ MAX_VELOCITY }; // 4000 rpm
        uint32_t profileAcceleration{ 5'000 }; // 5000 rpm/s
        uint32_t profileDeceleration{ 5'000 }; // 5000 rpm/s
        uint32_t quickStopDeceleration{ 10'000 }; // 10'000 rpm/s

        escon2.PVM_SetParameters(
            maxVelocity,
            profileAcceleration,
            profileDeceleration,
            quickStopDeceleration);

        /* --------------------- [Step C] Enable Device ----------------------- */
        escon2.EnablePower();
        std::cout << "[LOG] Device state: " << DeviceStateName(escon2.GetDeviceState()) << "\n";

        /* --------------------- [Step D] Set Target Velocity -------------------- */
        int32_t velocity{ 0 };
        escon2.PVM_ApplyVelocity(velocity);

        /* --------------------- [Step E] Start Move ------------------------ */
        // print out control info
        std::cout << "[LOG] ------------------------- Terminal Interface ------------------------- \n";
        std::cout << "\n(+) to increase by 100rpm | (-) to decrease by 100rpm\n"
            "(q) to quit               | (s) toggle quick stop\n\n";

        bool enableQuickstop = false;

        for (;;)
        {
            /* --------------- Check if Controller is in Fault Mode --------------- */
            if (escon2.IsInFaultState())
            {
                std::cout << "\n[ERROR] ESCON2 entered state 'Fault' - the device has switched its power stage off.\n"
                             "        Read the error in Motion Studio, fix its cause, then restart this program;\n"
                             "        it clears the fault on startup.\n";
                escon2.Disconnect();
                return EXIT_FAILURE;
            }

            /* -------------------------- Velocity Stats -------------------------- */
            int32_t speedAveraged = escon2.GetVelocityAveraged();

            std::cout << "averaged: " << std::setw(6) << speedAveraged << "rpm / target: " << std::setw(6) << velocity << "rpm  "
                      << std::setw(10) << (enableQuickstop ? "QUICK STOP" : "") << "\r";

            /* ---------------------- Keyboard Input Handling --------------------- */
            if (!HandleKeyboardInput(escon2, velocity, enableQuickstop))
            {
                break;
            }

            std::this_thread::sleep_for(10ms);
        }

        /* ----------------------------- Exit Sequence ---------------------------- */
        escon2.DisablePower();
        std::cout << "[LOG] Power stage switched off - the shaft coasts to a stop.\n";
        escon2.Disconnect();
        std::cout << "[LOG] ESCON2 disconnected!\n";
    }
    catch (const MotionLibraryError& error)
    {
        // The device or the Motion Library rejected an operation. what() carries the
        // abort code and the library's description of it; AbortCode() is there if you
        // want to react to a specific code.
        std::cout << "\n\r[ERROR] ESCON2: " << error.what() << "\n";
        return EXIT_FAILURE;
    }
    catch (const std::exception& error)
    {
        // Everything else: a violated precondition of this example, out of memory, ...
        std::cout << "\n\r[ERROR] " << error.what() << "\n";
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}


namespace
{
    static_assert(MAX_VELOCITY <= static_cast<uint32_t>(std::numeric_limits<int32_t>::max()),
        "MAX_VELOCITY must fit in int32_t for signed velocity operations.");

    constexpr int32_t MAX_VELOCITY_SIGNED{ static_cast<int32_t>(MAX_VELOCITY) };
    constexpr int32_t MIN_VELOCITY_SIGNED{ -MAX_VELOCITY_SIGNED };

    constexpr int32_t VELOCITY_STEP_CW{ 100 };
    constexpr int32_t VELOCITY_STEP_CCW{ -100 };

    void ApplyVelocityDelta(MotionDevicePVM& Controller, int32_t& Velocity, bool EnableQuickstop, int32_t Delta)
    {
        Velocity = std::clamp(Velocity + Delta, MIN_VELOCITY_SIGNED, MAX_VELOCITY_SIGNED);

        if (!EnableQuickstop)
        {
            Controller.PVM_ApplyVelocity(Velocity);
        }
    }

    void ToggleQuickStop(MotionDevicePVM& Controller, int32_t& Velocity, bool& EnableQuickstop)
    {
        EnableQuickstop = !EnableQuickstop;

        if (EnableQuickstop)
        {
            Controller.PVM_ActivateQuickStop();
        }
        else
        {
            Controller.PVM_ReleaseQuickStop();
            Controller.PVM_ApplyVelocity(Velocity);
        }

        std::cout << "\n[LOG] Device state: " << DeviceStateName(Controller.GetDeviceState()) << "\n";
    }

    bool HandleKeyboardInput(MotionDevicePVM& Controller, int32_t& Velocity, bool& EnableQuickstop)
    {
        bool keepRunning = true;

        if (_kbhit())
        {
            int last_char = _getch();

            // Arrow, function and similar keys arrive as two codes; the first is 0 or
            // 0xE0. Read and drop the second one, or it would be taken for a command.
            if (last_char == 0 || last_char == 0xE0)
            {
                (void)_getch();
                return keepRunning;
            }

            char input = static_cast<char>(std::tolower(static_cast<unsigned char>(last_char)));

            switch (input)
            {
            case 'q':
                std::cout << "\n[LOG] Quitting - switching the power stage off.\n";
                keepRunning = false;
                break;

            case '+':
                ApplyVelocityDelta(Controller, Velocity, EnableQuickstop, VELOCITY_STEP_CW);
                break;

            case '-':
                ApplyVelocityDelta(Controller, Velocity, EnableQuickstop, VELOCITY_STEP_CCW);
                break;

            case 's':
                ToggleQuickStop(Controller, Velocity, EnableQuickstop);
                break;

            default:
                break;
            }
        }

        return keepRunning;
    }

    bool TryRecoverFromFault(MotionDevicePVM& Controller)
    {
        bool recovered = true;

        if (Controller.IsInFaultState())
        {
            std::cout << "[ERROR] ESCON2 controller is in fault mode, trying to reset.\n";
            Controller.ClearFault();

            if (Controller.IsInFaultState())
            {
                std::cout << "[ERROR] ESCON2 controller still in fault mode, stopping program.\n";
                recovered = false;
            }
            else
            {
                std::cout << "[LOG] ESCON2 controller successfully reset.\n";
            }
        }

        return recovered;
    }
}

