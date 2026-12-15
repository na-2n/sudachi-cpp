// Implementation of the public C++ API on top of the cxx-generated bridge.

#include "sudachi/sudachi.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "rust/cxx.h"
#include "sudachi-cxx/include/memory.h"
#include "sudachi-cxx/src/ffi.rs.h"

namespace sudachi {
    namespace {
        static_assert(static_cast<int>(SplitMode::A) == static_cast<int>(ffi::SplitMode::A));
        static_assert(static_cast<int>(SplitMode::B) == static_cast<int>(ffi::SplitMode::B));
        static_assert(static_cast<int>(SplitMode::C) == static_cast<int>(ffi::SplitMode::C));

        ffi::SplitMode to_ffi(SplitMode m) noexcept { return static_cast<ffi::SplitMode>(m); }
        SplitMode from_ffi(ffi::SplitMode m) noexcept { return static_cast<SplitMode>(m); }

        /// Runs `f`, translating Rust errors (and cxx's UTF-8 checks) into sudachi::Error.
        template<class F>
        decltype(auto) guarded(F&& f)
        {
            try {
                return std::forward<F>(f)();
            } catch (const rust::Error& e) {
                throw Error{e.what()};
            } catch (const std::invalid_argument& e) {
                throw Error{e.what()};
            }
        }

        /// Takes ownership of a Rust box.
        template<class T>
        detail::RustPtr<T> adopt(rust::Box<T> box) noexcept
        {
            return detail::RustPtr<T>{box.into_raw()};
        }

        std::string_view view(rust::Str s) noexcept { return {s.data(), s.size()}; }

        rust::Str to_rust(std::string_view s) { return rust::Str{s.data(), s.size()}; }

        rust::String to_rust(const std::filesystem::path& p)
        {
            const auto u8 = p.u8string();
            return rust::String{reinterpret_cast<const char*>(u8.data()), u8.size()};
        }

        ffi::MemoryBlob to_blob(const DictionaryData& data)
        {
            const auto bytes = data.bytes();
            return {data.owner(), reinterpret_cast<const std::uint8_t*>(bytes.data()),
                    bytes.size()};
        }

        std::vector<std::string_view> views(rust::Slice<const rust::String> strings)
        {
            std::vector<std::string_view> out;
            out.reserve(strings.size());
            for (const auto& s : strings)
                out.emplace_back(s.data(), s.size());
            return out;
        }
    } // namespace

    //
    // detail
    //

    void detail::RustDeleter::operator()(ffi::Dictionary* p) const noexcept
    {
        if (p)
            (void)rust::Box<ffi::Dictionary>::from_raw(p);
    }
    void detail::RustDeleter::operator()(ffi::Tokenizer* p) const noexcept
    {
        if (p)
            (void)rust::Box<ffi::Tokenizer>::from_raw(p);
    }
    void detail::RustDeleter::operator()(ffi::MorphemeList* p) const noexcept
    {
        if (p)
            (void)rust::Box<ffi::MorphemeList>::from_raw(p);
    }

    //
    // DictionaryData
    //

    DictionaryData::DictionaryData(std::vector<std::byte> bytes)
    {
        auto owned = std::make_shared<const std::vector<std::byte>>(std::move(bytes));
        _bytes = *owned;
        _owner = std::move(owned);
    }

    DictionaryData DictionaryData::copy(std::span<const std::byte> bytes)
    {
        return DictionaryData{std::vector<std::byte>(bytes.begin(), bytes.end())};
    }

    //
    // Dictionary
    //

    Dictionary::Dictionary(const DictionaryOptions& options)
    {
        _ptr = guarded([&] {
            ffi::DictionaryOptions o;
            o.config_file = to_rust(options.config_file);
            o.config_json = rust::String{options.config_json};
            o.resource_dir = to_rust(options.resource_dir);
            o.system_dict = to_rust(options.system_dict);
            o.user_dicts.reserve(options.user_dicts.size());
            for (const auto& p : options.user_dicts)
                o.user_dicts.push_back(to_rust(p));

            auto memory = std::make_unique<ffi::MemoryDictionaries>();
            if (options.system_dict_data)
                memory->system = to_blob(*options.system_dict_data);
            memory->user.reserve(options.user_dict_data.size());
            for (const auto& d : options.user_dict_data)
                memory->user.push_back(to_blob(d));
            return adopt(ffi::dictionary_new(o, std::move(memory)));
        });
    }

    Dictionary::Dictionary(const std::filesystem::path& system_dict)
        : Dictionary{DictionaryOptions{.system_dict = system_dict}}
    {}

    Dictionary::Dictionary(DictionaryData system_dict)
        : Dictionary{DictionaryOptions{.system_dict_data = std::move(system_dict)}}
    {}

    Dictionary::Dictionary(const Dictionary& other)
        : _ptr{other._ptr ? adopt(other._ptr->clone_box()) : nullptr}
    {}

    Dictionary& Dictionary::operator=(const Dictionary& other)
    {
        if (this != &other)
            *this = Dictionary{other};
        return *this;
    }

    Tokenizer Dictionary::tokenizer(SplitMode mode) const
    {
        return Tokenizer{adopt(_ptr->tokenizer(to_ffi(mode)))};
    }

    MorphemeList Dictionary::lookup(std::string_view surface) const
    {
        return MorphemeList{guarded([&] { return adopt(_ptr->lookup(to_rust(surface))); })};
    }

    std::size_t Dictionary::part_of_speech_count() const { return _ptr->pos_count(); }

    std::vector<std::string_view> Dictionary::part_of_speech(std::uint16_t id) const
    {
        if (id >= _ptr->pos_count())
            throw std::out_of_range{"sudachi: invalid part of speech id"};
        return views(_ptr->pos(id));
    }

    std::optional<std::uint16_t> Dictionary::part_of_speech_id(
        std::span<const std::string_view> pos) const
    {
        std::vector<rust::Str> parts;
        parts.reserve(pos.size());
        guarded([&] {
            for (auto p : pos)
                parts.push_back(to_rust(p));
        });
        const auto id = _ptr->pos_id({parts.data(), parts.size()});
        if (id < 0)
            return std::nullopt;
        return static_cast<std::uint16_t>(id);
    }

    //
    // Tokenizer
    //

    MorphemeList Tokenizer::tokenize(std::string_view text) { return tokenize(text, mode()); }

    MorphemeList Tokenizer::tokenize(std::string_view text, SplitMode mode)
    {
        return MorphemeList{
            guarded([&] { return adopt(_ptr->tokenize(to_rust(text), to_ffi(mode))); })};
    }

    SplitMode Tokenizer::mode() const { return from_ffi(_ptr->mode()); }

    void Tokenizer::set_mode(SplitMode mode) { _ptr->set_mode(to_ffi(mode)); }

    //
    // MorphemeList
    //

    std::size_t MorphemeList::size() const noexcept { return _ptr ? _ptr->len() : 0; }

    Morpheme MorphemeList::at(std::size_t i) const
    {
        if (i >= size())
            throw std::out_of_range{"sudachi: morpheme index out of range"};
        return (*this)[i];
    }

    std::string_view MorphemeList::text() const { return view(_ptr->text()); }

    std::int32_t MorphemeList::internal_cost() const { return _ptr->internal_cost(); }

    //
    // Morpheme
    //

    std::string_view Morpheme::surface() const { return view(_list->surface(_index)); }
    std::size_t Morpheme::begin() const { return _list->begin(_index); }
    std::size_t Morpheme::end() const { return _list->end(_index); }
    std::size_t Morpheme::begin_c() const { return _list->begin_c(_index); }
    std::size_t Morpheme::end_c() const { return _list->end_c(_index); }

    std::vector<std::string_view> Morpheme::part_of_speech() const
    {
        return views(_list->part_of_speech(_index));
    }
    std::uint16_t Morpheme::part_of_speech_id() const { return _list->part_of_speech_id(_index); }

    std::string_view Morpheme::dictionary_form() const
    {
        return view(_list->dictionary_form(_index));
    }
    std::string_view Morpheme::normalized_form() const
    {
        return view(_list->normalized_form(_index));
    }
    std::string_view Morpheme::reading_form() const { return view(_list->reading_form(_index)); }
    std::string_view Morpheme::user_data() const { return view(_list->user_data(_index)); }

    bool Morpheme::is_oov() const { return _list->is_oov(_index); }
    std::uint32_t Morpheme::word_id() const { return _list->word_id(_index); }
    std::int32_t Morpheme::dictionary_id() const { return _list->dictionary_id(_index); }

    std::span<const std::int32_t> Morpheme::synonym_group_ids() const
    {
        const auto ids = _list->synonym_group_ids(_index);
        return {ids.data(), ids.size()};
    }

    std::int32_t Morpheme::total_cost() const { return _list->total_cost(_index); }

    MorphemeList Morpheme::split(SplitMode mode) const
    {
        return MorphemeList{guarded([&] { return adopt(_list->split(_index, to_ffi(mode))); })};
    }
} // namespace sudachi
