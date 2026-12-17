module;

#include "Core/TrustedNonblocking.h"

#include <array>
#include <atomic>
#include <concepts>
#include <cstddef>

export module SequenceTree.Processor:CommandFifo;

import SequenceTree.Libraries;

/*
    CommandFifo stores commands from one thread so a second thread can
    read them in the order they arrived. Each queue supports one writer
    and one reader. For example, VirtualMidiOutput uses a CommandFifo to
    pass MIDI messages and their scheduled times from the audio thread
    to the thread that sends the messages through the virtual MIDI port.

    When the queue is full, CommandFifo drops the incoming command and
    sets the overflowed flag so the reader can detect a lost command.
*/

template <typename Command, int Capacity = 512>
class CommandFifo
{
public:

    void push(const Command& command) noexcept [[clang::nonblocking]]
    {
        TRUSTED_NONBLOCKING(const auto scope = fifo.write(1));

        if (scope.blockSize1 > 0) {
            buffer[static_cast<std::size_t>(scope.startIndex1)] = command;
        }
        else if (scope.blockSize2 > 0) {
            buffer[static_cast<std::size_t>(scope.startIndex2)] = command;
        }
        else {
            overflowed.store(true);
        }
    }

    template <std::invocable<const Command&> ApplyCommand>
    void drain(ApplyCommand&& apply)
    {
        const auto scope = fifo.read(fifo.getNumReady());

        scope.forEach([this, &apply](int readIndex) {
            const std::size_t index = static_cast<std::size_t>(readIndex);

            apply(buffer[index]);
        });
    }

    bool hasPending() const
    {
        return fifo.getNumReady() > 0;
    }

    std::atomic<bool> overflowed { false };

private:

    juce::AbstractFifo fifo { Capacity };

    std::array<Command, Capacity> buffer {};
};
