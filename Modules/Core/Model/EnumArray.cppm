module;

#include <array>
#include <cstddef>
#include <type_traits>
#include <utility>

export module SequenceTree.Core:EnumArray;

/*
    EnumArray gives each value of a scoped enum its own entry in a fixed table. The enum
    values must start at zero and increase by one in the same order as the entries.

    NodeInfo::kindTraits uses a node kind to look up playback properties. ValueField uses
    a paint layer to select the buffer a brush stroke changes. Each table accepts only its
    own enum, so the compiler catches a mix-up between a layer and a node kind.
*/

export template <typename Enum, typename Value, std::size_t count>
    requires std::is_scoped_enum_v<Enum>
struct EnumArray
{
    constexpr auto& operator[](this auto& table, Enum key) noexcept [[clang::nonblocking]]
    {
        const auto ordinal = std::to_underlying(key);
        const auto index   = static_cast<std::size_t>(ordinal);

        return table.values[index];
    }

    std::array<Value, count> values {};
};
