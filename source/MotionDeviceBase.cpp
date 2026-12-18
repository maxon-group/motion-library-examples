/**
* @file        MotionDeviceBase.cpp
* @brief       Implementation of MotionDeviceBase.
* @copyright   Copyright (c) 2026 maxon international ag
* @license     BSD 3-Clause License, see LICENSE
*              in the root folder of this repository.
*              SPDX-License-Identifier: BSD-3-Clause
*/

#include "MotionDeviceBase.h"

#include <sstream>
#include <thread>

using namespace std::literals;

using maxon::detail::CheckAbortCode;
using maxon::detail::Require;

namespace
{
    /// Time given to the device to apply a new operation mode before reading it back.
    constexpr auto MODE_SWITCH_SETTLE_TIME = 10ms;

    /// Time given to the device to process a fault reset request.
    constexpr auto FAULT_RESET_SETTLE_TIME = 10ms;

    /// Interval between two statusword reads while waiting for a state.
    constexpr auto STATUSWORD_POLL_INTERVAL = 1ms;
}


MotionDeviceBase::~MotionDeviceBase() noexcept
{
    (void)DisconnectCore();
}

void MotionDeviceBase::ConnectUsingGUI()
{
    Require(m_DeviceHandle == nullptr, "ConnectUsingGUI: already connected - call Disconnect() first");

    DWORD resultCode{ 0x0 };
    m_DeviceHandle = VCS2_OpenDeviceDlg(&resultCode);

    CheckAbortCode(resultCode, "ConnectUsingGUI: connection to controller failed");
    Require(m_DeviceHandle != nullptr, "ConnectUsingGUI: no device selected - dialog cancelled, or device already in use");
}

void MotionDeviceBase::Connect(std::string DeviceName, std::string ProtocolStackName, std::string InterfaceName, std::string PortName)
{
    Require(m_DeviceHandle == nullptr, "Connect: already connected - call Disconnect() first");

    DWORD resultCode{ 0x0 };

    // VCS2_OpenDevice takes non-const char*, hence the by-value std::string parameters.
    m_DeviceHandle = VCS2_OpenDevice(
        DeviceName.data(),
        ProtocolStackName.data(),
        InterfaceName.data(),
        PortName.data(),
        &resultCode);

    CheckAbortCode(resultCode, "Connect: connection to controller failed");
    Require(m_DeviceHandle != nullptr, "Connect: device handle is 0 - device already in use?");
}

void MotionDeviceBase::Disconnect()
{
    CheckAbortCode(DisconnectCore(), "Disconnect: closing the device failed");
}


/* ------------------------------------------------------------------------ */
/*                            Device state machine                          */
/* ------------------------------------------------------------------------ */

void MotionDeviceBase::DisablePower()
{
    // «Disable voltage» is defined from every powered state, including 'Quick Stop
    // Active', and leads straight to 'Switch On Disabled'.
    TransitionTo(Controlword::cDisableVoltage, DeviceState::State_SwitchOnDisabled);
}

void MotionDeviceBase::EnablePower()
{
    if (GetDeviceState() == DeviceState::State_OperationEnabled)
    {
        return;
    }

    // Startup path of the device state machine (transitions 2, 3, 4). It begins with
    // «Disable voltage» because that command is accepted in every state, so the
    // sequence works wherever the device starts - at the price of switching the power
    // stage off briefly if it was on.
    TransitionTo(Controlword::cDisableVoltage,  DeviceState::State_SwitchOnDisabled);
    TransitionTo(Controlword::cShutdown,        DeviceState::State_ReadyToSwitchOn);
    TransitionTo(Controlword::cEnableOperation, DeviceState::State_OperationEnabled);
}

void MotionDeviceBase::SetModeOfOperation(OperationMode NewMode)
{
    WriteObject(MOBJ_MODES_OF_OPERATION, static_cast<int8_t>(NewMode));

    // The device applies the mode asynchronously: give it a moment, then confirm
    // through 'Modes of operation display'.
    std::this_thread::sleep_for(MODE_SWITCH_SETTLE_TIME);

    int8_t ModeOfOperationDisplay = 0x00;
    ReadObject(MOBJ_MODES_OF_OPERATION_DISPLAY, ModeOfOperationDisplay);

    Require(ModeOfOperationDisplay == static_cast<int8_t>(NewMode),
        "SetModeOfOperation: the device reports a different mode than the one that was set");
}

DeviceState MotionDeviceBase::GetDeviceState()
{
    uint16_t statusword = 0x00;
    ReadObject(MOBJ_STATUSWORD, statusword);
    return static_cast<DeviceState>(statusword & STATUSWORD_MASK);
}

bool MotionDeviceBase::IsInFaultState()
{
    return GetDeviceState() == DeviceState::State_Fault;
}

void MotionDeviceBase::ClearFault()
{
    if (IsInFaultState())
    {
        WriteObject(MOBJ_CONTROLWORD, Controlword::cFaultReset);

        std::this_thread::sleep_for(FAULT_RESET_SETTLE_TIME);
    }
}

/* ------------------------------------------------------------------------ */
/*                              Measured values                             */
/* ------------------------------------------------------------------------ */

int32_t MotionDeviceBase::GetVelocityAveraged()
{
    int32_t speedAveraged{ 0x0 };
    ReadObject(MOBJ_VELOCITY_ACTUAL_AVERAGED, speedAveraged);
    return speedAveraged;
}

/* ------------------------------------------------------------------------ */
/*                             Internal helpers                             */
/* ------------------------------------------------------------------------ */

void MotionDeviceBase::TransitionTo(uint16_t ControlwordValue, DeviceState TargetState,
                                    std::chrono::milliseconds Timeout)
{
    WriteObject(MOBJ_CONTROLWORD, ControlwordValue);

    StateWaitResult const waitResult = WaitForDeviceState(TargetState, Timeout);

    if (waitResult == StateWaitResult::Reached)
    {
        return;
    }

    // Naming the state the device is stuck in tells the reader which transition
    // failed - e.g. 'Ready To Switch On' when the motor supply is missing.
    DeviceState const actualState = GetDeviceState();

    std::ostringstream oss;
    oss << (waitResult == StateWaitResult::Fault ? "Device entered fault while switching to '"
                                                 : "Timeout while switching to '")
        << DeviceStateName(TargetState) << "' - device is in '" << DeviceStateName(actualState) << "'";
    throw std::runtime_error(oss.str());
}

MotionDeviceBase::StateWaitResult MotionDeviceBase::WaitForDeviceState(DeviceState TargetState, std::chrono::milliseconds Timeout)
{
    std::chrono::time_point const deadline = std::chrono::steady_clock::now() + Timeout;

    StateWaitResult waitResult = StateWaitResult::Timeout;
    bool finished = false;

    for (;;)
    {
        DeviceState state = GetDeviceState();

        if (state == TargetState)
        {
            waitResult = StateWaitResult::Reached;
            finished = true;
        }
        else if (state == DeviceState::State_Fault || state == DeviceState::State_FaultReactionActive)
        {
            waitResult = StateWaitResult::Fault;
            finished = true;
        }
        else if (std::chrono::steady_clock::now() >= deadline)
        {
            waitResult = StateWaitResult::Timeout;
            finished = true;
        }
        else
        {
            std::this_thread::sleep_for(STATUSWORD_POLL_INTERVAL); // don't hammer the bus
        }

        if (finished)
        {
            break;
        }
    }

    return waitResult;
}

uint32_t MotionDeviceBase::DisconnectCore() noexcept
{
    uint32_t resultCode = AC_SUCCESS;

    if (m_DeviceHandle != nullptr)
    {
        DWORD closeResultCode{ 0x0 };
        VCS2_CloseDevice(m_DeviceHandle, &closeResultCode);
        resultCode = closeResultCode;

        if (resultCode == AC_SUCCESS)
        {
            m_DeviceHandle = nullptr;
        }
    }

    return resultCode;
}

