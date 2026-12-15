// C++ type shared with the Rust side of the cxx bridge: dictionary images
// held in memory, together with whatever keeps them alive.
//
// Internal: not part of the public C++ interface.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "rust/cxx.h"

namespace sudachi::ffi {
    /// Bytes of one dictionary and an optional owner keeping them alive.
    struct MemoryBlob {
        std::shared_ptr<const void> owner;
        const std::uint8_t* data = nullptr;
        std::size_t size = 0;

        rust::Slice<const std::uint8_t> bytes() const noexcept { return {data, size}; }
    };

    /// In-memory dictionaries passed to `dictionary_new`. Owned by the Rust
    /// dictionary once loaded, and never modified after that.
    struct MemoryDictionaries {
        std::optional<MemoryBlob> system;
        std::vector<MemoryBlob> user;

        bool has_system() const noexcept { return system.has_value(); }
        rust::Slice<const std::uint8_t> system_bytes() const noexcept
        {
            return system ? system->bytes() : rust::Slice<const std::uint8_t>{};
        }
        std::size_t user_count() const noexcept { return user.size(); }
        rust::Slice<const std::uint8_t> user_bytes(std::size_t i) const noexcept
        {
            return user[i].bytes();
        }
    };
} // namespace sudachi::ffi
