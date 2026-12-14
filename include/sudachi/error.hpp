/// @file
/// @brief Exception type thrown by the sudachi bindings.
#pragma once

#include <stdexcept>

namespace sudachi {
    /// @brief Thrown when a sudachi.rs operation fails.
    ///
    /// Covers configuration and dictionary loading errors, analysis errors and
    /// invalid (non UTF-8) input text.
    class Error : public std::runtime_error {
    public:
        using std::runtime_error::runtime_error;
    };
} // namespace sudachi
