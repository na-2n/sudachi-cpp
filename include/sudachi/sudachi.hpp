/// @file
/// @brief Umbrella header for the sudachi C++ bindings.
///
/// @code
/// sudachi::Dictionary dict{sudachi::DictionaryOptions{.system_dict = "system.dic"}};
/// auto tokenizer = dict.tokenizer(sudachi::SplitMode::C);
/// for (sudachi::Morpheme m : tokenizer.tokenize("東京都に行った")) {
///     std::cout << m.surface() << '\t' << m.dictionary_form() << '\n';
/// }
/// @endcode
#pragma once

#include "sudachi/dictionary.hpp"
#include "sudachi/error.hpp"
#include "sudachi/morpheme.hpp"
#include "sudachi/split_mode.hpp"
#include "sudachi/tokenizer.hpp"
