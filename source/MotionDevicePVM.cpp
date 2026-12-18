/**
* @file        MotionDevicePVM.cpp
* @brief       Implementation of MotionDevicePVM.
* @copyright   Copyright (c) 2026 maxon international ag
* @license     BSD 3-Clause License, see LICENSE
*              in the root folder of this repository.
*              SPDX-License-Identifier: BSD-3-Clause
*/

#include "MotionDevicePVM.h"

using maxon::detail::Require;

void MotionDevicePVM::PVM_SetParameters(uint32_t MaxProfileVelocity, uint32_t ProfileAccel, uint32_t ProfileDecel, uint32_t QuickStopDecel)
{
    WriteObject(MOBJ_MAX_PROFILE_VELOCITY, MaxProfileVelocity);
    WriteObject(MOBJ_PROFILE_ACCELERATION, ProfileAccel);
    WriteObject(MOBJ_PROFILE_DECELERATION, ProfileDecel);
    WriteObject(MOBJ_QUICK_STOP_DECELERATION, QuickStopDecel);

    // Motion profile type will not be set, as only trapezoidal form exists
}

void MotionDevicePVM::PVM_ApplyVelocity(int32_t TargetVelocity)
{
    // In any other state the «Enable operation» command below would act as a state
    // transition - switching the power stage on, or releasing a quick stop.
    Require(GetDeviceState() == DeviceState::State_OperationEnabled,
        "PVM_ApplyVelocity: the drive must be in 'Operation Enabled' - call EnablePower() first");

    WriteObject(MOBJ_TARGET_VELOCITY, TargetVelocity);

    // Re-issuing «Enable operation» is what applies the new target velocity;
    // this is step E of the PVM sequence in the ESCON2 Application Notes.
    WriteObject(MOBJ_CONTROLWORD, Controlword::cEnableOperation);
}

void MotionDevicePVM::PVM_ActivateQuickStop(std::chrono::milliseconds Timeout)
{
    // Precondition: quick stop is only defined from 'Operation Enabled'.
    Require(GetDeviceState() == DeviceState::State_OperationEnabled,
        "PVM_ActivateQuickStop: quick stop requires the device to be in 'Operation Enabled'");

    TransitionTo(Controlword::cQuickStop, DeviceState::State_QuickStopActive, Timeout);
}

void MotionDevicePVM::PVM_ReleaseQuickStop()
{
    Require(GetDeviceState() == DeviceState::State_QuickStopActive,
        "PVM_ReleaseQuickStop: releasing quick stop requires the device to be in 'Quick Stop Active'");

    TransitionTo(Controlword::cEnableOperation, DeviceState::State_OperationEnabled);
}
