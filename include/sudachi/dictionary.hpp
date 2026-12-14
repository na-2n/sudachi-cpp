/// @file
/// @brief Dictionary loading and lookup.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "sudachi/detail.hpp"
#include "sudachi/morpheme.hpp"
#include "sudachi/split_mode.hpp"
#include "sudachi/tokenizer.hpp"

namespace sudachi {
    /// @brief Options for loading a Dictionary.
    ///
    /// Empty values mean "not set". Relative paths inside the configuration are
    /// resolved against, in order: `resource_dir`, the config's own `path` key,
    /// the directory of `config_file`, and finally the resources embedded in
    /// sudachi.rs.
    struct DictionaryOptions {
        /// `sudachi.json` to load. Defaults to the configuration embedded in sudachi.rs.
        std::filesystem::path config_file;
        /// Inline JSON configuration; takes precedence over `config_file`.
        std::string config_json;
        /// Directory searched first when resolving resource files.
        std::filesystem::path resource_dir;
        /// System dictionary (`system.dic`), overriding the configuration.
        std::filesystem::path system_dict;
        /// User dictionaries, appended to those in the configuration.
        std::vector<std::filesystem::path> user_dicts;
    };

    /// @brief A loaded Sudachi dictionary (system dictionary, user dictionaries
    ///        and plugins).
    ///
    /// Copies are cheap and share the same underlying data, which is immutable
    /// and safe to use from multiple threads. Tokenizers and morpheme lists keep
    /// the data alive, so they may outlive the Dictionary object they came from.
    class Dictionary {
    public:
        /// @brief Loads a dictionary.
        /// @throws Error if the configuration or a dictionary cannot be loaded.
        explicit Dictionary(const DictionaryOptions& options);

        /// @brief Loads a system dictionary with the default configuration.
        /// @throws Error on failure.
        explicit Dictionary(const std::filesystem::path& system_dict);

        Dictionary(const Dictionary& other);
        Dictionary& operator=(const Dictionary& other);
        Dictionary(Dictionary&&) noexcept = default;
        Dictionary& operator=(Dictionary&&) noexcept = default;
        ~Dictionary() = default;

        /// @brief Creates a tokenizer using this dictionary.
        [[nodiscard]] Tokenizer tokenizer(SplitMode mode = SplitMode::C) const;

        /// @brief Finds all entries whose surface matches `surface` exactly
        ///        (after input normalization).
        /// @throws Error on failure.
        [[nodiscard]] MorphemeList lookup(std::string_view surface) const;

        /// @brief Number of distinct parts of speech.
        [[nodiscard]] std::size_t part_of_speech_count() const;

        /// @brief Components of a part of speech id.
        /// @throws std::out_of_range if `id >= part_of_speech_count()`.
        [[nodiscard]] std::vector<std::string_view> part_of_speech(std::uint16_t id) const;

        /// @brief Looks up the id of a part of speech given its 6 components.
        /// @return The id, or `std::nullopt` if no such part of speech exists.
        [[nodiscard]] std::optional<std::uint16_t> part_of_speech_id(
            std::span<const std::string_view> pos) const;

    private:
        explicit Dictionary(detail::RustPtr<ffi::Dictionary> ptr) noexcept
            : _ptr{std::move(ptr)}
        {}

        detail::RustPtr<ffi::Dictionary> _ptr;
    };
} // namespace sudachi
