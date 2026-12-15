> [!NOTE]
> **LLM Disclaimer:** these bindings are entirely vibecoded

# sudachi-cpp

C++ bindings for [sudachi.rs](https://github.com/WorksApplications/sudachi.rs).

```cpp
#include <sudachi/sudachi.hpp>

sudachi::Dictionary dict{sudachi::DictionaryOptions{.system_dict = "system_core.dic"}};
auto tokenizer = dict.tokenizer(sudachi::SplitMode::C);

for (sudachi::Morpheme m : tokenizer.tokenize("早い茶色の狐が怠惰な犬を飛び越える")) {
    std::cout << m.surface() << '\t' << m.dictionary_form() << '\t' << m.reading_form() << '\n';
}
```

## Requirements

- CMake 3.24+
- A C++20 compiler
- Rust toolchain (`cargo`, Rust 1.88+)
- A Sudachi system dictionary, e.g. from
  [SudachiDict](https://github.com/WorksApplications/SudachiDict)
  (`vendor/sudachi.rs/fetch_dictionary.sh` downloads one).

## Building

```sh
git submodule update --init
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

The Rust part is built with [Corrosion](https://github.com/corrosion-rs/corrosion).
An installed Corrosion 0.6+ is used if `find_package` finds it. Otherwise v0.6.1
is downloaded at configure time. Cargo builds the bridge crate in `lib/rust/`
with sudachi.rs as a path dependency on `vendor/sudachi.rs`. It downloads cxx
and the other crates.io dependencies on the first build.

| Option                   | Default         | Description                                   |
|--------------------------|-----------------|-----------------------------------------------|
| `SUDACHI_BUILD_TESTS`    | ON (top level)  | Build `tests/`                                |
| `SUDACHI_BUILD_EXAMPLES` | ON (top level)  | Build `examples/`                             |
| `SUDACHI_BUILD_DOCS`     | OFF             | Add the `sudachi_docs` Doxygen target         |
| `SUDACHI_CARGO_FLAGS`    | empty           | Extra `cargo build` flags (e.g. `--offline`)  |

Debug configurations use Cargo's `dev` profile; all others use `--release`.
In `dev`, the Rust dependencies (sudachi.rs included) are still optimized, so
Debug builds tokenize at close to Release speed.

## Using it in another CMake project

```cmake
add_subdirectory(third_party/sudachi-cpp)   # or FetchContent
target_link_libraries(my_app PRIVATE sudachi::sudachi)
```

`sudachi::sudachi` is a static library. It links the Rust static archive and
the system libraries Rust needs automatically. The public headers in
`include/sudachi/` use only the standard library, so consumers never see Rust
or cxx types.

## API overview

| Type                         | Purpose                                                                  |
|------------------------------|--------------------------------------------------------------------------|
| `sudachi::DictionaryOptions` | Config file / inline JSON, resource dir, system and user dictionaries     |
| `sudachi::DictionaryData`    | A dictionary image in memory: owned, shared (`shared_ptr`) or borrowed   |
| `sudachi::Dictionary`        | Loaded dictionary; cheap to copy, thread-safe; creates tokenizers, lookups |
| `sudachi::Tokenizer`         | `tokenize(text[, mode])`; one per thread                                  |
| `sudachi::MorphemeList`      | Result; a `std::ranges::random_access_range` of `Morpheme`               |
| `sudachi::Morpheme`          | Surface, offsets, POS, dictionary/normalized/reading forms, `split()`, … |
| `sudachi::SplitMode`         | `A` (short), `B` (middle), `C` (named entity)                            |
| `sudachi::Error`             | Thrown on load/analysis failures and invalid UTF-8                        |

Strings are returned as `std::string_view`s and spans that point into the
owning `MorphemeList` (or `Dictionary`) without copying. They stay valid for as
long as that object is alive. Tokenizers and lists keep the dictionary data
alive themselves.

Dictionaries can also be loaded from memory instead of files, without copying
the image unless `DictionaryData::copy` is used:

```cpp
std::vector<std::byte> image = /* contents of system.dic */;
sudachi::Dictionary dict{sudachi::DictionaryData{std::move(image)}};

// or alongside other options; user_dict_data is appended after user_dicts
sudachi::Dictionary dict2{sudachi::DictionaryOptions{
    .system_dict_data = sudachi::DictionaryData::borrow(static_image),
    .user_dict_data = {sudachi::DictionaryData{owner, user_bytes}},
}};
```

Configuration follows sudachi.rs. Without `config_file`/`config_json` the
default `sudachi.json` embedded in sudachi.rs is used. Plugins can be the
bundled ones (`com.worksap.nlp.sudachi.*`) or shared libraries.

## Documentation

```sh
cmake -S . -B build -DSUDACHI_BUILD_DOCS=ON
cmake --build build --target sudachi_docs   # -> build/docs/html/index.html
```

## Layout

```
include/sudachi/   public headers (include root: include/)
lib/cpp/           C++ implementation of the public API
lib/rust/          Rust crate: cxx bridge (src/ffi.rs, include/memory.h), build script, Cargo manifest
tests/             tests, run against sudachi.rs' bundled test dictionary
examples/          sudachi_tokenize: a minimal CLI
vendor/            sudachi.rs and cxx (git submodules)
```
