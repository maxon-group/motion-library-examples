/**
* @file        MotionLibraryError.h
* @brief       How this wrapper reports failures of the Motion Library: the abort
*              codes it speaks in, the exception it throws, and the checks that
*              raise it.
* @copyright   Copyright (c) 2026 maxon international ag
* @license     BSD 3-Clause License, see LICENSE
*              in the root folder of this repository.
*              SPDX-License-Identifier: BSD-3-Clause
*/

#pragma once

#include <cstdint>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

#include <Windows.h>
#include "Win_MotionCmd.h"
#include "MotionObjects.h"

/// @brief Abort code reported by the Motion Library when an operation succeeded.
constexpr uint32_t AC_SUCCESS{ 0x00000000 }; // AC = Abort Code

/**
 * @brief Reports a failure of the underlying Motion Library.
 *
 * Carries the abort code alongside the message, so a caller can react to a specific
 * code. Refer to the 'Motion Library Specification' document for their meaning.
 */
class MotionLibraryError : public std::runtime_error
{
public:
    MotionLibraryError(uint32_t AbortCode, std::string Message)
        : std::runtime_error(std::move(Message))
        , m_AbortCode(AbortCode)
    {
    }

    /// @brief Abort code as reported by the Motion Library, or AC_SUCCESS if the
    ///        failure was detected by this wrapper rather than by the device.
    [[nodiscard]] uint32_t AbortCode() const noexcept { return m_AbortCode; }

private:
    uint32_t m_AbortCode;
};

/// @brief Implementation details of this wrapper. Not part of the public API.
namespace maxon::detail
{
    /// @brief Throws std::runtime_error with @p Message if @p Condition is false.
    inline void Require(bool Condition, std::string_view Message)
    {
        if (!Condition)
        {
            throw std::runtime_error(std::string(Message));
        }
    }

    /**
     * @brief Asks the Motion Library for its own description of an abort code.
     *
     * Wraps `VCS2_GetErrorInfo`. It does not need an open device, so a description is
     * available for connection failures too - `0x20000004` for instance reads
     * "Opening port error".
     *
     * @param AbortCode Code to describe.
     *
     * @return The description, or an empty string if the library has none - which is
     *         also the case for AC_SUCCESS.
     */
    inline std::string DescribeAbortCode(uint32_t AbortCode)
    {
        char description[512]{};
        if (!VCS2_GetErrorInfo(nullptr, AbortCode, description, sizeof(description) - 1))
        {
            return {};
        }

        description[sizeof(description) - 1] = '\0';
        return description;
    }

    /// @brief Appends " (error code: 0x… : description)" to a message.
    inline void AppendAbortCode(std::ostringstream& Stream, uint32_t AbortCode)
    {
        Stream << " (error code: 0x"
               << std::hex << std::setfill('0') << std::setw(8) << AbortCode << std::dec;

        std::string const description = DescribeAbortCode(AbortCode);
        if (!description.empty())
        {
            Stream << ": " << description;
        }

        Stream << ")";
    }

    /// @brief Throws MotionLibraryError if @p AbortCode is not AC_SUCCESS.
    inline void CheckAbortCode(uint32_t AbortCode, std::string_view Message)
    {
        if (AbortCode != AC_SUCCESS)
        {
            std::ostringstream oss;
            oss << Message;
            AppendAbortCode(oss, AbortCode);
            throw MotionLibraryError(AbortCode, oss.str());
        }
    }

    /**
     * @brief Validates one object access: abort code, return value and transfer size.
     *
     * On failure the message names the object and, where the Motion Library can supply
     * one, its own description of the abort code - so the reader does not have to look
     * the number up.
     *
     * @param Operation Direction, used in the message: `"read from"` or `"write to"`.
     * @param Object The accessed object; supplies index, subindex and expected length.
     * @param CallSucceeded Return value of the `VCS2_*Object` function.
     * @param AbortCode Abort code written by the `VCS2_*Object` function.
     * @param BytesTransferred Number of bytes the call reports as transferred.
     *
     * @throws MotionLibraryError if the access did not complete exactly as requested.
     */
    inline void CheckObjectAccess(std::string_view Operation, ObjectAddress const& Object,
                                  bool CallSucceeded, uint32_t AbortCode, uint32_t BytesTransferred)
    {
        if (CallSucceeded && AbortCode == AC_SUCCESS && BytesTransferred == Object.Length)
        {
            return;
        }

        std::ostringstream oss;
        oss << "Failed to " << Operation << " object 0x"
            << std::hex << std::uppercase << std::setfill('0') << std::setw(4) << Object.Index << ":"
            << std::setw(2) << static_cast<unsigned>(Object.SubIndex) << std::dec << std::nouppercase;

        if (AbortCode != AC_SUCCESS)
        {
            AppendAbortCode(oss, AbortCode);
        }
        else if (!CallSucceeded)
        {
            oss << " (call rejected by the Motion Library, no abort code reported)";
        }
        else
        {
            oss << " (transferred " << BytesTransferred << " of " << Object.Length << " bytes)";
        }

        throw MotionLibraryError(AbortCode, oss.str());
    }

} // namespace maxon::detail
