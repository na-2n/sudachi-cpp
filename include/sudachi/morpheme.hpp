/// @file
/// @brief Analysis results: MorphemeList and the Morpheme view into it.
#pragma once

#include <compare>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <string_view>
#include <vector>

#include "sudachi/detail.hpp"
#include "sudachi/split_mode.hpp"

namespace sudachi {
    class MorphemeList;

    /// @brief A single morpheme, viewed through the MorphemeList that owns it.
    ///
    /// This is a cheap, copyable handle. It (and every `std::string_view` or
    /// `std::span` it returns) is only valid while the owning MorphemeList is
    /// alive and has not been moved from.
    class Morpheme {
    public:
        /// @brief The text of the morpheme, as it appears in the input.
        [[nodiscard]] std::string_view surface() const;

        /// @brief Byte offset of the morpheme start in the input text.
        [[nodiscard]] std::size_t begin() const;
        /// @brief Byte offset one past the morpheme end in the input text.
        [[nodiscard]] std::size_t end() const;
        /// @brief Code point offset of the morpheme start in the input text.
        [[nodiscard]] std::size_t begin_c() const;
        /// @brief Code point offset one past the morpheme end in the input text.
        [[nodiscard]] std::size_t end_c() const;

        /// @brief Part of speech components (6 entries, e.g. `名詞,固有名詞,...`).
        [[nodiscard]] std::vector<std::string_view> part_of_speech() const;
        /// @brief Part of speech id; see Dictionary::part_of_speech().
        [[nodiscard]] std::uint16_t part_of_speech_id() const;

        /// @brief Dictionary (lemma) form, e.g. `食べる` for `食べ`.
        [[nodiscard]] std::string_view dictionary_form() const;
        /// @brief Normalized form, unifying spelling variants.
        [[nodiscard]] std::string_view normalized_form() const;
        /// @brief Reading in katakana.
        [[nodiscard]] std::string_view reading_form() const;
        /// @brief User-defined data from the dictionary entry (may be empty).
        [[nodiscard]] std::string_view user_data() const;

        /// @brief Whether the morpheme is out of vocabulary.
        [[nodiscard]] bool is_oov() const;
        /// @brief Raw word id (dictionary id in the upper bits, entry id below).
        [[nodiscard]] std::uint32_t word_id() const;
        /// @brief Id of the dictionary containing the word: 0 for the system
        ///        dictionary, 1+ for user dictionaries, -1 for OOV.
        [[nodiscard]] std::int32_t dictionary_id() const;
        /// @brief Synonym group ids of the word.
        [[nodiscard]] std::span<const std::int32_t> synonym_group_ids() const;
        /// @brief Total path cost from the start of the sentence.
        [[nodiscard]] std::int32_t total_cost() const;

        /// @brief Index of this morpheme in its list.
        [[nodiscard]] std::size_t index() const noexcept { return _index; }

        /// @brief Splits this morpheme using a (finer) mode.
        /// @return The sub-morphemes, or a single-element list if no split applies.
        /// @throws Error on failure.
        [[nodiscard]] MorphemeList split(SplitMode mode) const;

        /// @brief True if both refer to the same element of the same list.
        friend bool operator==(const Morpheme&, const Morpheme&) = default;

    private:
        friend class MorphemeList;
        Morpheme(const ffi::MorphemeList* list, std::size_t index) noexcept
            : _list{list}, _index{index}
        {}

        const ffi::MorphemeList* _list;
        std::size_t _index;
    };

    /// @brief Result of an analysis: a sequence of morphemes.
    ///
    /// Move-only. Satisfies `std::ranges::random_access_range`, yielding
    /// Morpheme values.
    class MorphemeList {
    public:
        /// @brief Random access iterator producing Morpheme values.
        class iterator {
        public:
            using iterator_concept = std::random_access_iterator_tag;
            using iterator_category = std::input_iterator_tag; ///< Yields prvalues.
            using value_type = Morpheme;
            using difference_type = std::ptrdiff_t;
            using reference = Morpheme;

            iterator() = default;

            Morpheme operator*() const noexcept { return {_list, _index}; }
            Morpheme operator[](difference_type n) const noexcept
            {
                return {_list, _index + static_cast<std::size_t>(n)};
            }

            iterator& operator++() noexcept
            {
                ++_index;
                return *this;
            }
            iterator operator++(int) noexcept
            {
                auto t = *this;
                ++_index;
                return t;
            }
            iterator& operator--() noexcept
            {
                --_index;
                return *this;
            }
            iterator operator--(int) noexcept
            {
                auto t = *this;
                --_index;
                return t;
            }
            iterator& operator+=(difference_type n) noexcept
            {
                _index += static_cast<std::size_t>(n);
                return *this;
            }
            iterator& operator-=(difference_type n) noexcept { return *this += -n; }
            friend iterator operator+(iterator it, difference_type n) noexcept { return it += n; }
            friend iterator operator+(difference_type n, iterator it) noexcept { return it += n; }
            friend iterator operator-(iterator it, difference_type n) noexcept { return it -= n; }
            friend difference_type operator-(const iterator& a, const iterator& b) noexcept
            {
                return static_cast<difference_type>(a._index)
                     - static_cast<difference_type>(b._index);
            }
            friend bool operator==(const iterator& a, const iterator& b) noexcept
            {
                return a._index == b._index;
            }
            friend auto operator<=>(const iterator& a, const iterator& b) noexcept
            {
                return a._index <=> b._index;
            }

        private:
            friend class MorphemeList;
            iterator(const ffi::MorphemeList* list, std::size_t index) noexcept
                : _list{list}, _index{index}
            {}

            const ffi::MorphemeList* _list = nullptr;
            std::size_t _index = 0;
        };

        using value_type = Morpheme;
        using size_type = std::size_t;
        using const_iterator = iterator;

        MorphemeList(MorphemeList&&) noexcept = default;
        MorphemeList& operator=(MorphemeList&&) noexcept = default;
        ~MorphemeList() = default;

        /// @brief Number of morphemes.
        [[nodiscard]] std::size_t size() const noexcept;
        /// @brief Whether the list has no morphemes.
        [[nodiscard]] bool empty() const noexcept { return size() == 0; }

        /// @brief Unchecked element access.
        [[nodiscard]] Morpheme operator[](std::size_t i) const noexcept { return {_ptr.get(), i}; }
        /// @brief Bounds-checked element access.
        /// @throws std::out_of_range if `i >= size()`.
        [[nodiscard]] Morpheme at(std::size_t i) const;

        [[nodiscard]] iterator begin() const noexcept { return {_ptr.get(), 0}; }
        [[nodiscard]] iterator end() const noexcept { return {_ptr.get(), size()}; }

        /// @brief The whole analyzed input text.
        [[nodiscard]] std::string_view text() const;
        /// @brief Cost of the whole path (last minus first morpheme total cost).
        [[nodiscard]] std::int32_t internal_cost() const;

    private:
        friend class Morpheme;
        friend class Tokenizer;
        friend class Dictionary;
        explicit MorphemeList(detail::RustPtr<ffi::MorphemeList> ptr) noexcept
            : _ptr{std::move(ptr)}
        {}

        detail::RustPtr<ffi::MorphemeList> _ptr;
    };
} // namespace sudachi
