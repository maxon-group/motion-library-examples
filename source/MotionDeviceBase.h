/**
* @file        MotionDeviceBase.h
* @brief       Device class wrapping the maxon Motion Library: connection, object
*              access and the device state machine.
* @copyright   Copyright (c) 2026 maxon international ag
* @license     BSD 3-Clause License, see LICENSE
*              in the root folder of this repository.
*              SPDX-License-Identifier: BSD-3-Clause
*/

#pragma once

#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <type_traits>

#include <Windows.h>
#include "Win_MotionCmd.h"
#include "MotionObjects.h"
#include "MotionLibraryError.h"

/**
 * @brief Owns the connection to one motor controller and drives its state machine.
 *
 * The class covers two things a caller needs before any motion is possible, and the
 * methods below are grouped accordingly:
 *
 * - **the session**: opening and closing the connection, and reading and writing
 *   objects of the object dictionary. This part is generic - it is the same for any
 *   controller the Motion Library can talk to, and for any operation mode.
 * - **axis control**: the device state machine, which decides whether the power
 *   stage is on and whether the device accepts a set value at all.
 *
 * What is *not* here is the set value itself: commanding a velocity, a torque or a
 * position depends on the operation mode, and each mode adds its own methods in a
 * derived class such as MotionDevicePVM.
 *
 * One object owns one connection: it can neither be copied nor moved, and the
 * destructor closes the connection. A freshly constructed object is not connected;
 * open the connection with Connect() or ConnectUsingGUI().
 */
class MotionDeviceBase
{
public:

    MotionDeviceBase() = default;

    MotionDeviceBase(MotionDeviceBase const&) = delete;
    MotionDeviceBase& operator=(MotionDeviceBase const&) = delete;
    MotionDeviceBase(MotionDeviceBase&&) = delete;
    MotionDeviceBase& operator=(MotionDeviceBase&&) = delete;

    virtual ~MotionDeviceBase() noexcept;

    /* ------------------------------------------------------------------------ */
    /*                                 Connection                               */
    /* ------------------------------------------------------------------------ */

    /**
     * @brief Opens a connection, letting the user pick the device in a dialog.
     *
     * Wraps `VCS2_OpenDeviceDlg`. The dialog also shows the values Connect() accepts
     * on this machine, which makes it the way to find them out for a new setup.
     *
     * @throws std::runtime_error if the object is already connected or no device was
     *         selected.
     * @throws MotionLibraryError if the connection failed.
     */
    void ConnectUsingGUI();

    /**
     * @brief Opens the connection to the device described by the parameters.
     *
     * Wraps `VCS2_OpenDevice`.
     *
     * @param DeviceName Controller type, e.g. `"ESCON2"`.
     * @param ProtocolStackName Communication protocol, e.g. `"MAXON SERIAL V2"`.
     * @param InterfaceName Physical interface the controller is attached to, e.g. `"USB"`.
     * @param PortName Port on that interface, e.g. `"USB0"`.
     *
     * @throws std::runtime_error if the object is already connected.
     * @throws MotionLibraryError if the connection could not be established - because
     *         the parameters do not describe a reachable device, or because another
     *         application already holds it.
     */
    void Connect(std::string DeviceName, std::string ProtocolStackName, std::string InterfaceName, std::string PortName);

    /**
     * @brief Closes the connection. Wraps `VCS2_CloseDevice`.
     *
     * Calling it twice is harmless; the second call does nothing. The destructor
     * closes the connection as well, so this is only needed to close it earlier or
     * to see a failure to close.
     *
     * @throws MotionLibraryError if the device could not be closed.
     */
    void Disconnect();

    /* ------------------------------------------------------------------------ */
    /*                             Object dictionary                            */
    /* ------------------------------------------------------------------------ */

    /**
     * @brief Reads one object from the device's object dictionary.
     *
     * Use this for objects that have no dedicated method on this class. MotionObjects.h
     * lists the objects this library uses; declare further ones there, taking index,
     * subindex and type from the ESCON2 Firmware Specification. The `Object_t<T>` tag
     * makes the access type-checked: an object declared as `Object_t<uint16_t>` can
     * only be read into a `uint16_t`.
     *
     * @param Object Object to read, e.g. `MOBJ_STATUSWORD`.
     * @param Value Receives the value; left untouched if the read fails.
     *
     * @throws MotionLibraryError if the read failed.
     */
    template <typename T, std::enable_if_t<std::is_integral_v<T> || std::is_enum_v<T>, int> = 0>
    void ReadObject(Object_t<T> const& Object, T& Value)
    {
        DWORD NrOfBytesRead{};
        DWORD ErrorCode{};
        uint64_t TempValue{};
        BOOL const CallSucceeded = VCS2_GetObject(m_DeviceHandle, Object.Index, Object.SubIndex,
            &TempValue, Object.Length, &NrOfBytesRead, &ErrorCode);

        maxon::detail::CheckObjectAccess("read from", Object, CallSucceeded != FALSE, ErrorCode, NrOfBytesRead);

        Value = static_cast<T>(TempValue);
    }

    /**
     * @brief Writes one object to the device's object dictionary.
     *
     * Counterpart of ReadObject(); the same notes apply.
     *
     * @param Object Object to write, e.g. `MOBJ_CONTROLWORD`.
     * @param Value Value to write.
     *
     * @throws MotionLibraryError if the write failed.
     */
    template <typename T, std::enable_if_t<std::is_integral_v<T> || std::is_enum_v<T>, int> = 0>
    void WriteObject(Object_t<T> const& Object, T Value)
    {
        DWORD NrOfBytesWritten{};
        DWORD ErrorCode{};
        BOOL const CallSucceeded = VCS2_SetObject(m_DeviceHandle, Object.Index, Object.SubIndex,
            &Value, Object.Length, &NrOfBytesWritten, &ErrorCode);

        maxon::detail::CheckObjectAccess("write to", Object, CallSucceeded != FALSE, ErrorCode, NrOfBytesWritten);
    }

    /* ------------------------------------------------------------------------ */
    /*                            Device state machine                          */
    /* ------------------------------------------------------------------------ */

    /**
     * @brief Switches the power stage off, from any state the device may be in.
     *
     * @warning The power stage is switched off without a deceleration ramp, so the
     *          shaft coasts to a stop rather than being braked. If you need a braked
     *          stop, bring the axis to standstill first - PVM_ApplyVelocity(0) or a
     *          quick stop - and call DisablePower() once it has stopped.
     *
     * @throws std::runtime_error if the device faults or does not switch off in time.
     * @throws MotionLibraryError if a statusword or controlword access failed.
     */
    void DisablePower();

    /**
     * @brief Switches the power stage on and enables the drive function.
     *
     * Walks the device through the startup sequence of the state machine and returns
     * once it reports 'Operation Enabled'. Does nothing if it is already there. The
     * motor is energized afterwards and follows the target velocity of the active
     * operation mode.
     *
     * From any other state - including 'Quick Stop Active' and 'Switched On' - the
     * sequence passes through 'Switch On Disabled' first, i.e. the power stage is
     * switched off briefly before it is enabled.
     *
     * @throws std::runtime_error if the device faults or a step does not complete in
     *         time - a device in fault state must be cleared with ClearFault() first.
     * @throws MotionLibraryError if a statusword or controlword access failed.
     */
    void EnablePower();

    /**
     * @brief Selects the operation mode and verifies that the device accepted it.
     *
     * The mode must be set before the drive is enabled. Out of the box the ESCON2 is
     * not in Profile Velocity Mode, so this call is required rather than optional.
     *
     * @param NewMode Mode to switch to, e.g. `OperationMode::PROFILE_VELOCITY_MODE`.
     *
     * @throws std::runtime_error if the device reports a different mode afterwards.
     * @throws MotionLibraryError if an object access failed.
     */
    void SetModeOfOperation(OperationMode NewMode);

    /**
     * @brief Reads the statusword and returns the device state it encodes.
     * @throws MotionLibraryError if the statusword could not be read.
     */
    [[nodiscard]] DeviceState GetDeviceState();

    /**
     * @brief Whether the device is in state 'Fault' and needs ClearFault().
     * @throws MotionLibraryError if the statusword could not be read.
     */
    [[nodiscard]] bool IsInFaultState();

    /**
     * @brief Requests a fault reset, if the device is in fault state.
     *
     * Returns without checking the result: whether a fault can be cleared depends on
     * its cause, so the caller has to verify with IsInFaultState() afterwards.
     *
     * @throws MotionLibraryError if an object access failed.
     */
    void ClearFault();

    /* ------------------------------------------------------------------------ */
    /*                              Measured values                            */
    /* ------------------------------------------------------------------------ */

    /**
     * @brief Averaged actual velocity in rpm, as measured by the device.
     * @throws MotionLibraryError if the object could not be read.
     */
    [[nodiscard]] int32_t GetVelocityAveraged();

protected:

    /**
     * @brief Default time allowed for one state transition to complete.
     *
     * The device state machine itself runs at 1 kHz, but the action a transition
     * triggers may take longer - switching on, for instance, calibrates the current
     * sensor. This is the budget for the whole step, including the round trip over
     * the communication interface.
     */
    static constexpr std::chrono::milliseconds TRANSITION_TIMEOUT{ 100 };

    /// @brief Outcome of waiting for a device state.
    enum class StateWaitResult
    {
        Reached,
        Fault,
        Timeout
    };

    /**
     * @brief Polls the statusword until the device reaches @p TargetState.
     *
     * Returns early with StateWaitResult::Fault if the device enters 'Fault' or
     * 'Fault Reaction Active' instead, so a failing transition does not have to wait
     * out the whole timeout.
     *
     * @param TargetState State to wait for.
     * @param Timeout How long to poll before giving up.
     *
     * @throws MotionLibraryError if the statusword could not be read.
     */
    [[nodiscard]] StateWaitResult WaitForDeviceState(DeviceState TargetState, std::chrono::milliseconds Timeout);

    /**
     * @brief Issues one device control command and waits until the device reports
     *        @p TargetState.
     *
     * @param ControlwordValue Device control command, e.g. `Controlword::cShutdown`.
     * @param TargetState State the device must reach for the transition to count.
     * @param Timeout How long to wait before giving up.
     *
     * @throws std::runtime_error on fault or timeout, naming @p TargetState and the
     *         state the device is actually in.
     * @throws MotionLibraryError if the controlword could not be written or the
     *         statusword not be read.
     */
    void TransitionTo(uint16_t ControlwordValue, DeviceState TargetState,
        std::chrono::milliseconds Timeout = TRANSITION_TIMEOUT);

private:

    uint32_t DisconnectCore() noexcept;

    HANDLE m_DeviceHandle{ nullptr };
};

