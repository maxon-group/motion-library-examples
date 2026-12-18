/**
* @file        MotionObjects.h
* @brief       The ESCON2 object dictionary as data, plus the device states and the
*              controlword bits and commands.
* @copyright   Copyright (c) 2026 maxon international ag
* @license     BSD 3-Clause License, see LICENSE
*              in the root folder of this repository.
*              SPDX-License-Identifier: BSD-3-Clause
*/

#pragma once

#include <cstdint>

/// @brief Address of one object in the object dictionary, plus its size in bytes.
struct ObjectAddress
{
    uint16_t Index;
    uint8_t SubIndex;
    uint32_t Length;
};

/**
 * @brief An object of the object dictionary, tagged with the C++ type of its value.
 *
 * The tag lets ReadObject()/WriteObject() check at compile time that a value of the
 * right type is used; the length is derived from that type.
 */
template <typename T>
struct Object_t : ObjectAddress
{
    using ValueType = T;

    constexpr Object_t(uint16_t Index, uint8_t SubIndex)
        : ObjectAddress{ Index, SubIndex, static_cast<uint32_t>(sizeof(T)) }
    {
    }
};

/* -------------------------------------------------------------------------- */
/*                             States and commands                            */
/* -------------------------------------------------------------------------- */

/**
 * @brief The states of the ESCON2 device state machine.
 *
 * The values are statusword bit patterns, already reduced to the bits that
 * identify the state - compare a statusword against them only after masking it
 * with STATUSWORD_MASK.
 */
enum class DeviceState : uint16_t
{
    State_NotReadyToSwitchOn = 0x0000,
    State_SwitchOnDisabled = 0x0040,
    State_ReadyToSwitchOn = 0x0021,
    State_SwitchedOn = 0x0023,
    State_OperationEnabled = 0x0027,
    State_QuickStopActive = 0x0007,
    State_FaultReactionActive = 0x000F,
    State_Fault = 0x0008
};

/**
 * @brief Mask that selects the statusword bits which identify the device state.
 *
 * All other statusword bits (voltage enabled, warning, target reached, remote, ...)
 * are status information and must be masked out before comparing against a
 * DeviceState value.
 */
constexpr uint16_t STATUSWORD_MASK = 0x006F;

/// @brief Name of a device state, spelled as in the ESCON2 Firmware Specification.
constexpr char const* DeviceStateName(DeviceState State)
{
    switch (State)
    {
    case DeviceState::State_NotReadyToSwitchOn:  return "Not Ready To Switch On";
    case DeviceState::State_SwitchOnDisabled:    return "Switch On Disabled";
    case DeviceState::State_ReadyToSwitchOn:     return "Ready To Switch On";
    case DeviceState::State_SwitchedOn:          return "Switched On";
    case DeviceState::State_OperationEnabled:    return "Operation Enabled";
    case DeviceState::State_QuickStopActive:     return "Quick Stop Active";
    case DeviceState::State_FaultReactionActive: return "Fault Reaction Active";
    case DeviceState::State_Fault:               return "Fault";
    }

    return "unknown state";
}

namespace Controlword
{
    constexpr uint16_t bSwitchOn = 1 << 0;
    constexpr uint16_t bEnabledVoltage = 1 << 1;
    constexpr uint16_t bQuickStop = 1 << 2;
    constexpr uint16_t bEnableOperation = 1 << 3;
    constexpr uint16_t bFaultReset = 1 << 7;
    constexpr uint16_t bPVMHalt = 1 << 8; // 'Halt' in PVM; the alternative to a quick stop

    /* ---------------------- Device control commands ----------------------- */
    /* Bit patterns of the axis control commands, as listed in the ESCON2
     * Firmware Specification. */

    constexpr uint16_t cDisableVoltage = 0x0000;
    constexpr uint16_t cShutdown = static_cast<uint16_t>(bEnabledVoltage | bQuickStop);                        // 0x0006
    constexpr uint16_t cQuickStop = static_cast<uint16_t>(bSwitchOn | bEnabledVoltage | bEnableOperation);     // 0x000B
    constexpr uint16_t cEnableOperation = static_cast<uint16_t>(bSwitchOn | bEnabledVoltage | bQuickStop | bEnableOperation); // 0x000F
    constexpr uint16_t cFaultReset = bFaultReset;                                                              // 0x0080
}

/* -------------------------------------------------------------------------- */
/*                               Operation modes                              */
/* -------------------------------------------------------------------------- */

/**
 * @brief The operation modes of the ESCON2 - the value set of MOBJ_MODES_OF_OPERATION.
 *
 * The mode determines how the device interprets a set value, and which objects are
 * in effect. Only the mode implemented by this library is listed; add a value here
 * when adding support for another one.
 */
enum class OperationMode : int8_t
{
    PROFILE_VELOCITY_MODE = 3,
    // Uncomment if implemented
    // OPERATION_MODE_CSV = 9,
    // OPERATION_MODE_CST = 10,
    // OPERATION_MODE_IOVM = -121,
    // OPERATION_MODE_IOCM = -120
};

/* -------------------------------------------------------------------------- */
/*                                   Objects                                  */
/* -------------------------------------------------------------------------- */
/* Objects of the ESCON2 object dictionary as { index, subindex }; the length follows
 * from the value type. These are the objects this library uses. To access another
 * object, declare it here the same way - index, subindex and type are listed in the
 * ESCON2 Firmware Specification. */

inline constexpr Object_t<uint16_t> MOBJ_CONTROLWORD{ 0x6040, 0x00 };
inline constexpr Object_t<uint16_t> MOBJ_STATUSWORD{ 0x6041, 0x00 };

inline constexpr Object_t<int8_t> MOBJ_MODES_OF_OPERATION{ 0x6060, 0x00 };
inline constexpr Object_t<int8_t> MOBJ_MODES_OF_OPERATION_DISPLAY{ 0x6061, 0x00 };

inline constexpr Object_t<int32_t> MOBJ_TARGET_VELOCITY{ 0x60FF, 0x00 };
inline constexpr Object_t<int32_t> MOBJ_VELOCITY_ACTUAL_AVERAGED{ 0x30D3, 0x01 };

inline constexpr Object_t<uint32_t> MOBJ_MAX_PROFILE_VELOCITY{ 0x607F, 0x00 };
inline constexpr Object_t<uint32_t> MOBJ_MAX_MOTOR_SPEED{ 0x6080, 0x00 };

inline constexpr Object_t<uint32_t> MOBJ_PROFILE_ACCELERATION{ 0x6083, 0x00 };
inline constexpr Object_t<uint32_t> MOBJ_PROFILE_DECELERATION{ 0x6084, 0x00 };
inline constexpr Object_t<uint32_t> MOBJ_QUICK_STOP_DECELERATION{ 0x6085, 0x00 };

// Motor parameters, as configured in Motion Studio. Not used by the example; listed
// so that you can read them back with ReadObject().
inline constexpr Object_t<uint16_t> MOBJ_MOTOR_TYPE{ 0x6402, 0x00 };
inline constexpr Object_t<uint32_t> MOBJ_NOMINAL_CURRENT{ 0x3001, 0x01 };
inline constexpr Object_t<uint8_t>  MOBJ_NUMBER_OF_POLE_PAIRS{ 0x3001, 0x03 };
inline constexpr Object_t<uint16_t> MOBJ_THERMAL_TIME_CONSTANT_WINDING{ 0x3001, 0x04 };
inline constexpr Object_t<uint32_t> MOBJ_TORQUE_CONSTANT{ 0x3001, 0x05 };
