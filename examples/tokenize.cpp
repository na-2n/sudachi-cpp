// Tokenizes lines from stdin and prints one morpheme per line, similar to
// the sudachi CLI:  surface \t part-of-speech \t normalized form
//
// Usage: sudachi_tokenize <system.dic> [A|B|C] [sudachi.json]

#include <sudachi/sudachi.hpp>

#include <iostream>
#include <string>

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cerr << "usage: " << argv[0] << " <system.dic> [A|B|C] [sudachi.json]\n";

        return 2;
    }

    const auto mode = sudachi::parse_split_mode(argc > 2 ? argv[2] : "C");
    if (!mode) {
        std::cerr << "invalid split mode\n";

        return 2;
    }

    try {
        const sudachi::Dictionary dict{sudachi::DictionaryOptions{
            .config_file = argc > 3 ? argv[3] : "",
            .system_dict = argv[1],
        }};

        auto tokenizer = dict.tokenizer(*mode);

        for (std::string line; std::getline(std::cin, line);) {
            for (sudachi::Morpheme m : tokenizer.tokenize(line)) {
                std::cout << m.surface() << '\t';

                const auto pos = m.part_of_speech();
                for (std::size_t i = 0; i < pos.size(); ++i) {
                    std::cout << (i ? "," : "") << pos[i];
                }

                std::cout << '\t' << m.normalized_form() << '\n';
            }
            std::cout << "EOS\n";
        }
    } catch (const sudachi::Error& e) {
        std::cerr << "error: " << e.what() << '\n';

        return 1;
    }
}
