#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <string_view>

/*
    The text of what scripts print, on its way from the audio thread to the rules window. It is a
    fixed ring of bytes with one writer and one reader: the audio thread copies a line in and gets
    back where it starts, which travels with the line's console command, and the window copies the
    line out when it reads that command, which frees the ring up to the line's end. Nothing waits
    and nothing allocates on the writing side; a line that does not fit in the space the window has
    not read yet is refused, and the writer sends a note that lines were left out instead. That
    note carries where the ring stood when the line was refused, and reading it frees whatever came
    before, so lines whose commands were lost on a full console queue cannot hold the ring for good.
    Reading never moves the freed point back.

    AudioUIBridge owns it beside the console queue; ScriptReporter writes and RulesBottomPanel reads.
*/

class ConsoleTextRing
{
public:

    std::optional<std::uint64_t> write(std::string_view text) noexcept [[clang::nonblocking]];

    juce::String read(std::uint64_t start, int length);

    static constexpr std::size_t capacity = 64 * 1024;

private:

    std::array<char, capacity> bytes {};

    std::atomic<std::uint64_t> written  { 0 };
    std::atomic<std::uint64_t> released { 0 };
};
