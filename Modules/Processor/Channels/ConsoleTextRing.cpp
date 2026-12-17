module;

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

module SequenceTree.Processor;

import SequenceTree.Libraries;

std::optional<std::uint64_t> ConsoleTextRing::write(std::string_view text) noexcept [[clang::nonblocking]]
{
    const std::uint64_t head = written.load(std::memory_order_relaxed);
    const std::uint64_t tail = released.load(std::memory_order_acquire);

    const std::uint64_t used = head - tail;
    const std::uint64_t end  = head + text.size();

    if (used + text.size() > capacity) {
        return std::nullopt;
    }

    for (std::size_t index = 0; index < text.size(); ++index) {
        const std::size_t position = static_cast<std::size_t>((head + index) % capacity);

        bytes[position] = text[index];
    }

    written.store(end, std::memory_order_release);

    return head;
}

juce::String ConsoleTextRing::read(std::uint64_t start, int length)
{
    const std::size_t byteCount = static_cast<std::size_t>(std::max(length, 0));

    const std::uint64_t end   = start + byteCount;
    const std::uint64_t freed = released.load(std::memory_order_relaxed);

    std::string text(byteCount, '\0');

    for (std::size_t index = 0; index < byteCount; ++index) {
        const std::size_t position = static_cast<std::size_t>((start + index) % capacity);

        text[index] = bytes[position];
    }

    if (end > freed) {
        released.store(end, std::memory_order_release);
    }

    return juce::String::fromUTF8(text.data(), static_cast<int>(byteCount));
}
