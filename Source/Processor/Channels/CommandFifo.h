#pragma once

#include "Core/Model/TrustedNonblocking.h"
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <concepts>

/*
    A fixed-size queue that one thread fills and another empties, in order, without either side
    locking or allocating, so the audio thread can sit at either end without waiting. When the queue
    is full a new item is dropped and the queue remembers that it overflowed, so the reader knows it
    missed something and has to catch up another way.

    It carries every message across the audio boundary: playback commands to the canvas, note
    preview requests to the audio thread, and MIDI to the virtual output port.
*/

template <typename Command, int Capacity = 512>
class CommandFifo
{
public:

    void push(const Command& command) noexcept [[clang::nonblocking]]
    {
        TRUSTED_NONBLOCKING(const auto scope = fifo.write(1));

        if (scope.blockSize1 > 0) {
            buffer[static_cast<size_t>(scope.startIndex1)] = command;
        }
        else if (scope.blockSize2 > 0) {
            buffer[static_cast<size_t>(scope.startIndex2)] = command;
        }
        else {
            overflowed.store(true);
        }
    }

    template <std::invocable<const Command&> ApplyCommand>
    void drain(ApplyCommand&& apply)
    {
        const auto scope = fifo.read(fifo.getNumReady());

        for (int i = 0; i < scope.blockSize1; ++i) {
            const size_t index = static_cast<size_t>(scope.startIndex1 + i);

            apply(buffer[index]);
        }

        for (int i = 0; i < scope.blockSize2; ++i) {
            const size_t index = static_cast<size_t>(scope.startIndex2 + i);

            apply(buffer[index]);
        }
    }

    constexpr bool hasPending() const
    {
        return fifo.getNumReady() > 0;
    }

    std::atomic<bool> overflowed { false };

private:

    juce::AbstractFifo fifo { Capacity };

    std::array<Command, Capacity> buffer {};
};
