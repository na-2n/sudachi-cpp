/// @file
/// @brief Text tokenization.
#pragma once

#include <string_view>

#include "sudachi/detail.hpp"
#include "sudachi/morpheme.hpp"
#include "sudachi/split_mode.hpp"

namespace sudachi {
    /// @brief Splits Japanese text into morphemes.
    ///
    /// Created by Dictionary::tokenizer(). A tokenizer reuses internal buffers
    /// between calls, so it is move-only and not thread-safe: use one tokenizer
    /// per thread.
    class Tokenizer {
    public:
        Tokenizer(Tokenizer&&) noexcept = default;
        Tokenizer& operator=(Tokenizer&&) noexcept = default;
        ~Tokenizer() = default;

        /// @brief Tokenizes UTF-8 `text` using the tokenizer's split mode.
        /// @throws Error on invalid UTF-8 or analysis failure.
        [[nodiscard]] MorphemeList tokenize(std::string_view text);

        /// @brief Tokenizes UTF-8 `text` using `mode` for this call only.
        /// @throws Error on invalid UTF-8 or analysis failure.
        [[nodiscard]] MorphemeList tokenize(std::string_view text, SplitMode mode);

        /// @brief The default split mode.
        [[nodiscard]] SplitMode mode() const;
        /// @brief Changes the default split mode.
        void set_mode(SplitMode mode);

    private:
        friend class Dictionary;
        explicit Tokenizer(detail::RustPtr<ffi::Tokenizer> ptr) noexcept
            : _ptr{std::move(ptr)}
        {}

        detail::RustPtr<ffi::Tokenizer> _ptr;
    };
} // namespace sudachi
