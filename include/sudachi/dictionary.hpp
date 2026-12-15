/// @file
/// @brief Dictionary loading and lookup.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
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
    /// @brief A dictionary image (the contents of a `.dic` file) held in memory.
    ///
    /// The bytes must stay valid and unchanged for as long as anything loaded
    /// from them is alive, including tokenizers and morpheme lists. How that is
    /// ensured depends on how the DictionaryData was made:
    /// - from a `std::vector` or with copy(), it owns the bytes;
    /// - with a `std::shared_ptr` owner, it shares ownership of them;
    /// - with borrow(), the caller keeps them alive (e.g. static data).
    ///
    /// No copy is made except by copy(). Copies of a DictionaryData share the
    /// same bytes.
    class DictionaryData {
    public:
        /// @brief Takes ownership of `bytes`.
        explicit DictionaryData(std::vector<std::byte> bytes);

        /// @brief Refers to `bytes`, keeping `owner` alive as long as they are used.
        DictionaryData(std::shared_ptr<const void> owner, std::span<const std::byte> bytes) noexcept
            : _owner{std::move(owner)}, _bytes{bytes}
        {}

        /// @brief Refers to `bytes` without owning them: the caller keeps them
        ///        alive for as long as anything loaded from them.
        [[nodiscard]] static DictionaryData borrow(std::span<const std::byte> bytes) noexcept
        {
            return DictionaryData{nullptr, bytes};
        }

        /// @brief Copies `bytes` into a new buffer owned by the result.
        [[nodiscard]] static DictionaryData copy(std::span<const std::byte> bytes);

        /// @brief The dictionary image.
        [[nodiscard]] std::span<const std::byte> bytes() const noexcept { return _bytes; }

        /// @brief What keeps the bytes alive (null if borrowed).
        [[nodiscard]] const std::shared_ptr<const void>& owner() const noexcept { return _owner; }

    private:
        std::shared_ptr<const void> _owner;
        std::span<const std::byte> _bytes;
    };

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
        /// In-memory system dictionary. If set, `system_dict` and the
        /// configuration's system dictionary are not read.
        std::optional<DictionaryData> system_dict_data;
        /// In-memory user dictionaries, appended after all those given by path.
        std::vector<DictionaryData> user_dict_data;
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

        /// @brief Loads an in-memory system dictionary with the default configuration.
        /// @throws Error on failure.
        explicit Dictionary(DictionaryData system_dict);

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
