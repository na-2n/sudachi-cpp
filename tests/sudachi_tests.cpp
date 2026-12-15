// Tests for the sudachi C++ bindings, using the small test dictionaries
// shipped with sudachi.rs. Minimal self-contained harness (no dependencies).

#include <sudachi/sudachi.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <functional>
#include <iostream>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {
int failures = 0;

#define CHECK(expr)                                                                      \
    do {                                                                                 \
        if (!(expr)) {                                                                   \
            ++failures;                                                                  \
            std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #expr "\n";   \
        }                                                                                \
    } while (false)

#define CHECK_THROWS(expr, type)                                                         \
    do {                                                                                 \
        bool thrown_ = false;                                                            \
        try {                                                                            \
            (void)(expr);                                                                \
        } catch (const type&) {                                                          \
            thrown_ = true;                                                              \
        }                                                                                \
        if (!thrown_) {                                                                  \
            ++failures;                                                                  \
            std::cerr << __FILE__ << ':' << __LINE__ << ": expected " #type ": " #expr "\n"; \
        }                                                                                \
    } while (false)

constexpr std::string_view test_config = R"({
    "systemDict": "system.dic.test",
    "userDict": ["user.dic.test"],
    "characterDefinitionFile": "char.def",
    "inputTextPlugin": [
        { "class": "com.worksap.nlp.sudachi.DefaultInputTextPlugin" }
    ],
    "oovProviderPlugin": [
        { "class": "com.worksap.nlp.sudachi.SimpleOovPlugin",
          "oovPOS": ["名詞", "普通名詞", "一般", "*", "*", "*"],
          "leftId": 8, "rightId": 8, "cost": 6000 }
    ],
    "pathRewritePlugin": [
        { "class": "com.worksap.nlp.sudachi.JoinNumericPlugin", "enableNormalize": true },
        { "class": "com.worksap.nlp.sudachi.JoinKatakanaOovPlugin",
          "oovPOS": ["名詞", "普通名詞", "一般", "*", "*", "*"], "minLength": 3 }
    ]
})";

sudachi::Dictionary load_test_dictionary() {
    return sudachi::Dictionary{sudachi::DictionaryOptions{
        .config_json = std::string{test_config},
        .resource_dir = SUDACHI_TEST_RESOURCES,
    }};
}

std::vector<std::byte> read_file(const std::filesystem::path& path) {
    std::ifstream in{path, std::ios::binary};
    if (!in) throw std::runtime_error{"cannot open " + path.string()};
    std::vector<char> chars{std::istreambuf_iterator<char>{in}, {}};
    const auto* first = reinterpret_cast<const std::byte*>(chars.data());
    return {first, first + chars.size()};
}

/// test_config without the dictionary paths, for dictionaries given in memory.
std::string memory_test_config() {
    std::string config{test_config};
    for (std::string_view key : {R"("systemDict": "system.dic.test",)",
                                 R"("userDict": ["user.dic.test"],)"}) {
        config.erase(config.find(key), key.size());
    }
    return config;
}

std::vector<std::string> surfaces(const sudachi::MorphemeList& list) {
    std::vector<std::string> out;
    for (sudachi::Morpheme m : list) out.emplace_back(m.surface());
    return out;
}

using Strings = std::vector<std::string>;
using Views = std::vector<std::string_view>;

// ---------------------------------------------------------------------------

void test_split_mode_helpers() {
    static_assert(sudachi::parse_split_mode("b") == sudachi::SplitMode::B);
    static_assert(!sudachi::parse_split_mode("D"));
    static_assert(sudachi::to_string(sudachi::SplitMode::A) == "A");
}

void test_basic_tokenize(sudachi::Dictionary& dict) {
    auto tok = dict.tokenizer();
    CHECK(tok.mode() == sudachi::SplitMode::C);

    const auto list = tok.tokenize("京都");
    CHECK(list.size() == 1);
    CHECK(!list.empty());
    CHECK(list.text() == "京都");

    const auto m = list[0];
    CHECK(m.surface() == "京都");
    CHECK(m.begin() == 0);
    CHECK(m.end() == std::string_view{"京都"}.size());
    CHECK(m.begin_c() == 0);
    CHECK(m.end_c() == 2);
    CHECK((m.part_of_speech() == Views{"名詞", "固有名詞", "地名", "一般", "*", "*"}));
    CHECK(m.reading_form() == "キョウト");
    CHECK(m.dictionary_id() == 0);
    CHECK(!m.is_oov());
    CHECK(std::ranges::equal(m.synonym_group_ids(), std::array{1, 5}));
    CHECK(m.index() == 0);
}

void test_forms(sudachi::Dictionary& dict) {
    auto tok = dict.tokenizer();
    const auto list = tok.tokenize("行っ");
    CHECK(list.size() == 1);
    CHECK(list[0].dictionary_form() == "行く");
    CHECK(list[0].normalized_form() == "行く");
    CHECK(list[0].reading_form() == "イッ");
    CHECK(list[0].user_data().empty());
}

void test_user_dictionary_and_oov(sudachi::Dictionary& dict) {
    auto tok = dict.tokenizer();

    const auto user = tok.tokenize("ぴらる");
    CHECK(user.size() == 1);
    CHECK(user[0].dictionary_id() == 1);
    CHECK(user[0].synonym_group_ids().empty());

    const auto oov = tok.tokenize("京");
    CHECK(oov.size() == 1);
    CHECK(oov[0].is_oov());
    CHECK(oov[0].dictionary_id() < 0);
}

void test_split_modes(sudachi::Dictionary& dict) {
    auto tok = dict.tokenizer();
    CHECK((surfaces(tok.tokenize("東京都")) == Strings{"東京都"}));
    CHECK((surfaces(tok.tokenize("東京都", sudachi::SplitMode::A)) == Strings{"東京", "都"}));
    CHECK(tok.mode() == sudachi::SplitMode::C); // per-call mode does not stick

    tok.set_mode(sudachi::SplitMode::A);
    CHECK(tok.mode() == sudachi::SplitMode::A);
    CHECK(tok.tokenize("東京都").size() == 2);

    auto c_tok = dict.tokenizer(sudachi::SplitMode::C);
    const auto list = c_tok.tokenize("東京都");
    const auto parts = list[0].split(sudachi::SplitMode::A);
    CHECK((surfaces(parts) == Strings{"東京", "都"}));
    CHECK(parts[1].begin() == std::string_view{"東京"}.size());
    CHECK(parts[1].begin_c() == 2);

    // No finer split: returns the morpheme itself.
    const auto same = c_tok.tokenize("京都")[0].split(sudachi::SplitMode::A);
    CHECK((surfaces(same) == Strings{"京都"}));
}

void test_offsets_with_normalization(sudachi::Dictionary& dict) {
    auto tok = dict.tokenizer();
    const auto list = tok.tokenize("京都…");
    CHECK(list.size() == 4);
    CHECK(list[1].surface() == "…");
    CHECK(list[1].normalized_form() == ".");
    CHECK(list[2].surface().empty());
    CHECK(list.at(3).end() == std::string_view{"京都…"}.size());
}

void test_ranges(sudachi::Dictionary& dict) {
    static_assert(std::ranges::random_access_range<sudachi::MorphemeList>);
    static_assert(std::ranges::sized_range<sudachi::MorphemeList>);

    auto tok = dict.tokenizer(sudachi::SplitMode::A);
    const auto list = tok.tokenize("東京都に行った");

    auto it = list.begin();
    CHECK((*(it + 1)).surface() == list[1].surface());
    CHECK(list.end() - list.begin() == static_cast<std::ptrdiff_t>(list.size()));

    auto rev = list | std::views::reverse | std::views::transform(&sudachi::Morpheme::surface);
    std::string joined;
    for (auto s : rev) joined.insert(0, s);
    CHECK(joined == "東京都に行った");

    CHECK_THROWS(list.at(list.size()), std::out_of_range);
}

void test_lookup_and_pos(sudachi::Dictionary& dict) {
    const auto entries = dict.lookup("京都");
    CHECK(entries.size() >= 1);
    for (auto m : entries) CHECK(m.surface() == "京都");

    CHECK(dict.part_of_speech_count() > 0);
    const std::array<std::string_view, 6> pos{"名詞", "固有名詞", "地名", "一般", "*", "*"};
    const auto id = dict.part_of_speech_id(pos);
    CHECK(id.has_value());
    if (id) CHECK(dict.part_of_speech(*id) == Views(pos.begin(), pos.end()));
    CHECK(!dict.part_of_speech_id(std::array<std::string_view, 2>{"名詞", "x"}));
    CHECK_THROWS(dict.part_of_speech(0xffff), std::out_of_range);
}

void test_lifetimes() {
    // Tokenizers and results keep the dictionary data alive.
    std::optional<sudachi::MorphemeList> list;
    {
        auto dict = load_test_dictionary();
        auto tok = dict.tokenizer();
        list.emplace(tok.tokenize("東京都"));
    }
    CHECK(list->size() == 1);
    CHECK((*list)[0].reading_form() == "トウキョウト");

    // Copies share the dictionary.
    auto a = load_test_dictionary();
    sudachi::Dictionary b = a;
    a = b;
    CHECK(b.tokenizer().tokenize("京都").size() == 1);

    // Moved-from lists are empty.
    sudachi::MorphemeList moved = std::move(*list);
    CHECK(list->empty()); // NOLINT(bugprone-use-after-move)
    CHECK(moved.size() == 1);
}

void test_errors(sudachi::Dictionary& dict) {
    CHECK_THROWS(sudachi::Dictionary{"/nonexistent/system.dic"}, sudachi::Error);
    CHECK_THROWS(sudachi::Dictionary{sudachi::DictionaryOptions{.config_json = "{ not json"}},
                 sudachi::Error);

    auto tok = dict.tokenizer();
    CHECK_THROWS(tok.tokenize("\xff\xfe"), sudachi::Error);
    CHECK(tok.tokenize("").empty());
}

void test_memory_dictionaries() {
    const std::filesystem::path resources{SUDACHI_TEST_RESOURCES};
    const auto config = memory_test_config();
    const auto check_dict = [](const sudachi::Dictionary& dict, bool with_user) {
        auto tok = dict.tokenizer();
        CHECK(surfaces(tok.tokenize("東京都に行った")).size() > 1);
        const auto user = tok.tokenize("ぴらる");
        if (with_user) {
            CHECK(user.size() == 1);
            CHECK(user[0].dictionary_id() == 1);
        } else {
            CHECK(std::ranges::none_of(
                user, [](sudachi::Morpheme m) { return m.dictionary_id() == 1; }));
        }
    };

    // Owned system dictionary, user dictionary sharing ownership. The
    // tokenizer outlives both the Dictionary and every caller-side handle.
    {
        std::optional<sudachi::Tokenizer> tok;
        {
            auto user_bytes =
                std::make_shared<const std::vector<std::byte>>(read_file(resources / "user.dic.test"));
            sudachi::Dictionary dict{sudachi::DictionaryOptions{
                .config_json = config,
                .resource_dir = resources,
                .system_dict_data = sudachi::DictionaryData{read_file(resources / "system.dic.test")},
                .user_dict_data = {sudachi::DictionaryData{user_bytes, *user_bytes}},
            }};
            check_dict(dict, true);
            tok.emplace(dict.tokenizer());
        }
        CHECK(tok->tokenize("ぴらる")[0].dictionary_id() == 1);
    }

    // Borrowed system dictionary only, user dictionary from a file path.
    {
        const auto system_bytes = read_file(resources / "system.dic.test");
        sudachi::Dictionary dict{sudachi::DictionaryOptions{
            .config_json = config,
            .resource_dir = resources,
            .user_dicts = {resources / "user.dic.test"},
            .system_dict_data = sudachi::DictionaryData::borrow(system_bytes),
        }};
        check_dict(dict, true);
    }

    // Copied system dictionary, no user dictionary.
    {
        const auto system_bytes = read_file(resources / "system.dic.test");
        sudachi::Dictionary dict{sudachi::DictionaryOptions{
            .config_json = config,
            .resource_dir = resources,
            .system_dict_data = sudachi::DictionaryData::copy(system_bytes),
        }};
        check_dict(dict, false);
    }

    // In-memory system dictionary overrides the configured path.
    {
        sudachi::Dictionary dict{sudachi::DictionaryOptions{
            .config_json = std::string{test_config},
            .resource_dir = resources,
            .system_dict = "/nonexistent/system.dic",
            .system_dict_data = sudachi::DictionaryData{read_file(resources / "system.dic.test")},
        }};
        check_dict(dict, true);
    }

    // Invalid data is reported, not crashed on.
    const std::vector<std::byte> garbage(64, std::byte{0x42});
    CHECK_THROWS(sudachi::Dictionary{sudachi::DictionaryData::copy(garbage)}, sudachi::Error);
    CHECK_THROWS(sudachi::Dictionary{sudachi::DictionaryData{std::vector<std::byte>{}}},
                 sudachi::Error);
    CHECK_THROWS((sudachi::Dictionary{sudachi::DictionaryOptions{
                     .config_json = config,
                     .resource_dir = resources,
                     .system_dict_data =
                         sudachi::DictionaryData{read_file(resources / "system.dic.test")},
                     .user_dict_data = {sudachi::DictionaryData::copy(garbage)},
                 }}),
                 sudachi::Error);
}

void test_threads(sudachi::Dictionary& dict) {
    std::vector<std::jthread> threads;
    std::array<std::size_t, 4> sizes{};
    for (std::size_t i = 0; i < sizes.size(); ++i) {
        threads.emplace_back([&, i] {
            auto tok = dict.tokenizer(sudachi::SplitMode::A);
            for (int n = 0; n < 100; ++n) sizes[i] = tok.tokenize("東京都に行った").size();
        });
    }
    threads.clear();
    for (auto s : sizes) CHECK(s == sizes[0] && s > 0);
}
} // namespace

int main() {
    try {
        test_split_mode_helpers();
        auto dict = load_test_dictionary();
        test_basic_tokenize(dict);
        test_forms(dict);
        test_user_dictionary_and_oov(dict);
        test_split_modes(dict);
        test_offsets_with_normalization(dict);
        test_ranges(dict);
        test_lookup_and_pos(dict);
        test_lifetimes();
        test_errors(dict);
        test_memory_dictionaries();
        test_threads(dict);
    } catch (const std::exception& e) {
        std::cerr << "unexpected exception: " << e.what() << '\n';
        return 1;
    }
    if (failures) {
        std::cerr << failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "all tests passed\n";
    return 0;
}
