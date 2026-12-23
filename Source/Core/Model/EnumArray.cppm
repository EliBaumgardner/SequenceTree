export module SequenceTree.Core:EnumArray;

import std;

/*
    EnumArray gives each value of a scoped enum its own entry in a fixed table. The enum
    values must start at zero and increase by one in the same order as the entries.

    NodeInfo::kindTraits, for example, uses a node kind to look up playback properties. Each table
    accepts only its own enum, so the compiler catches an entry looked up with the wrong one.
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
