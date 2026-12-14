/// @file
/// @brief Implementation details shared by the public headers.
/// @internal
#pragma once

#include <memory>

namespace sudachi {
    /// @cond INTERNAL
    namespace ffi {
        struct Dictionary;
        struct Tokenizer;
        struct MorphemeList;
    } // namespace ffi

    namespace detail {
        /// Releases objects owned by Rust (defined in the library).
        struct RustDeleter {
            void operator()(ffi::Dictionary* p) const noexcept;
            void operator()(ffi::Tokenizer* p) const noexcept;
            void operator()(ffi::MorphemeList* p) const noexcept;
        };

        /// Owning pointer to a Rust object.
        template<class T>
        using RustPtr = std::unique_ptr<T, RustDeleter>;
    } // namespace detail
    /// @endcond
} // namespace sudachi
