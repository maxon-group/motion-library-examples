/**
* @file        MotionDevicePVM.h
* @brief       Device class for Profile Velocity Mode: velocity limit and ramps,
*              target velocity, quick stop.
* @copyright   Copyright (c) 2026 maxon international ag
* @license     BSD 3-Clause License, see LICENSE
*              in the root folder of this repository.
*              SPDX-License-Identifier: BSD-3-Clause
*/

#pragma once

#include "MotionDeviceBase.h"

/**
 * @brief Runs a motor controller in Profile Velocity Mode (PVM).
 *
 * In this mode the axis turns at a commanded velocity, reaching it along a
 * configurable acceleration ramp. Select the mode with
 * SetModeOfOperation(OperationMode::PROFILE_VELOCITY_MODE) before using these
 * methods; the sequence is shown in the `profile_velocity_mode` example.
 */
class MotionDevicePVM : public MotionDeviceBase
{
public:
    /**
     * @brief Default time allowed for a quick stop to complete.
     *
     * Generous on purpose: it covers a device that reports 'Quick Stop Active' only
     * once the deceleration ramp has run to its end. With the values used by the PVM
     * example (4000 rpm, quick stop deceleration 10'000 rpm/s) the ramp takes 0.4 s.
     * Pass your own value to PVM_ActivateQuickStop() if you configure a gentler ramp.
     */
    static constexpr std::chrono::milliseconds QUICK_STOP_TIMEOUT{ 2000 };

    MotionDevicePVM() = default;
    ~MotionDevicePVM() override = default;

    /**
     * @brief Configures the velocity limit and the three ramps used in PVM.
     *
     * Write these before enabling the drive. All four values use the device's
     * configured units, which by default are rpm and rpm/s.
     *
     * @param MaxProfileVelocity Highest target velocity the device will accept [rpm].
     * @param ProfileAccel Ramp used when speeding up [rpm/s].
     * @param ProfileDecel Ramp used when slowing down [rpm/s].
     * @param QuickStopDecel Ramp used by PVM_ActivateQuickStop() [rpm/s].
     *
     * @throws MotionLibraryError if a value was rejected, e.g. because it exceeds
     *         the configured maximum motor speed.
     */
    void PVM_SetParameters(uint32_t MaxProfileVelocity, uint32_t ProfileAccel, uint32_t ProfileDecel, uint32_t QuickStopDecel);

    /**
     * @brief Sets a new target velocity and starts moving towards it.
     *
     * The axis accelerates along the configured ramp until it reaches @p TargetVelocity
     * and holds it. Call it again to change the velocity while running.
     *
     * @param TargetVelocity Target velocity [rpm]; the sign selects the direction of
     *        rotation, 0 decelerates the axis to a standstill.
     *
     * @throws std::runtime_error if the device is not in 'Operation Enabled' - call
     *         EnablePower() first, or PVM_ReleaseQuickStop() after a quick stop.
     * @throws MotionLibraryError if the target velocity or the controlword was rejected.
     */
    void PVM_ApplyVelocity(int32_t TargetVelocity);

    /**
     * @brief Brings the axis to a standstill on the quick stop ramp and keeps it there.
     *
     * The power stage stays enabled while the device is in 'Quick Stop Active', so the
     * axis is held at standstill under closed-loop control - a quick stop is not a
     * power-off.
     *
     * @param Timeout Time allowed for the device to report 'Quick Stop Active'.
     *
     * @throws std::runtime_error if the device is not in 'Operation Enabled', or if it
     *         faults or does not reach 'Quick Stop Active' within @p Timeout.
     * @throws MotionLibraryError if a statusword or controlword access failed.
     */
    void PVM_ActivateQuickStop(std::chrono::milliseconds Timeout = QUICK_STOP_TIMEOUT);

    /**
     * @brief Leaves the quick stop and returns the axis to normal operation.
     *
     * The target velocity object is left unchanged, so after the release the axis is
     * expected to accelerate back to the last commanded value. Call PVM_ApplyVelocity()
     * right afterwards with the value you want, as the example does.
     *
     * @throws std::runtime_error if the device is not in 'Quick Stop Active', or if it
     *         faults or does not reach 'Operation Enabled' in time.
     * @throws MotionLibraryError if a statusword or controlword access failed.
     */
    void PVM_ReleaseQuickStop();
};
