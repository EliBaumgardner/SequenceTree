export module SequenceTree.Core:EnumArray;

import "JuceKit/StandardMacros.h";
import "JuceKit/TrustedNonblocking.h";
import std;

/*
    EnumArray indexes a fixed table by a scoped enum. The compiler rejects keys from unrelated
    enums even if their numeric values coincide. Entries follow the order of the keys, starting at
    zero with no gaps.
*/

export template <typename Enum, typename Value, std::size_t count>
    requires std::is_scoped_enum_v<Enum>
struct EnumArray
{
    constexpr auto& operator[](this auto& table, Enum key) noexcept [[clang::nonblocking]]
    {
        const auto ordinal = std::to_underlying(key);
        const auto index   = static_cast<std::size_t>(ordinal);

        TRUSTED_NONBLOCKING(assert(index < count));

        return table.values[index];
    }

    std::array<Value, count> values {};
};
