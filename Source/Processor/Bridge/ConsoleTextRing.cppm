export module SequenceTree.Processor:ConsoleTextRing;

import "JuceKit/JuceProcessor.h";
import std;

/*
    ConsoleTextRing holds the text of lines printed by Luau rules during playback. The audio
    thread queues the location of each line for the rule editor. Reading a line releases all text
    through its end, so the editor must read in order. When space runs out the buffer refuses new
    text to protect unread lines.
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
