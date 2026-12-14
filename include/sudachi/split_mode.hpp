/// @file
/// @brief Granularity of tokenization.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace sudachi {
    /// @brief Sudachi split mode, from the shortest to the longest units.
    ///
    /// See https://github.com/WorksApplications/Sudachi#the-modes-of-splitting
    enum class SplitMode : std::uint8_t {
        A = 0, ///< Short units (similar to UniDic short units).
        B = 1, ///< Middle units.
        C = 2, ///< Named-entity units (the default).
    };

    /// @brief Parses `"A"`, `"B"` or `"C"` (case-insensitive).
    /// @return The mode, or `std::nullopt` for anything else.
    [[nodiscard]] constexpr std::optional<SplitMode> parse_split_mode(std::string_view s) noexcept
    {
        if (s == "A" || s == "a")
            return SplitMode::A;
        if (s == "B" || s == "b")
            return SplitMode::B;
        if (s == "C" || s == "c")
            return SplitMode::C;
        return std::nullopt;
    }

    /// @brief Returns `"A"`, `"B"` or `"C"`.
    [[nodiscard]] constexpr std::string_view to_string(SplitMode mode) noexcept
    {
        switch (mode) {
            case SplitMode::A:
                return "A";
            case SplitMode::B:
                return "B";
            case SplitMode::C:
                return "C";
        }
        return "C";
    }
} // namespace sudachi
