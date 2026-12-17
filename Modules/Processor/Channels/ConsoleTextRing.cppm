module;

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

export module SequenceTree.Processor:ConsoleTextRing;

import SequenceTree.Libraries;

/*
    ConsoleTextRing carries text printed by traversal scripts from ScriptReporter on the audio
    thread to RulesBottomPanel on the message thread. Each console command identifies the start
    and length of a line in this reusable buffer.

    ConsoleTextRing::read releases space after copying the text. If a new line will not fit, the
    audio thread reports omitted text instead of waiting for the editor.
*/

export class ConsoleTextRing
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
