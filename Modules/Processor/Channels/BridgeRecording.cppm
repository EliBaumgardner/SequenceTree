module;

#include <array>
#include <cstddef>

export module SequenceTree.Processor:BridgeRecording;

import SequenceTree.Core;

import :BridgeCommands;

/*
    BridgeRecording holds the display changes that playback collects while reconstructing
    a sequence at a new host position. AudioUIBridge keeps the latest node highlights,
    arrow progress and visit counts in fixed storage on the audio thread.

    TraversalSession saves the recording with each playback checkpoint. When playback resumes
    from a checkpoint, the saved clock and arrow start times tell AudioUIBridge::deliverRecording
    how far each arrow has progressed. AudioUIBridge skips connections that already ended during
    replay when it sends the final display changes to the editor.
*/

struct BridgeRecording
{
    struct RecordedArrow
    {
        BridgeCommands::ArrowCommand command;

        double recordedAtMs = 0.0;
    };

    template <typename Entry, std::size_t capacity>
    struct Buffer
    {
        std::array<Entry, capacity> entries {};

        std::size_t count = 0;
    };

    static constexpr std::size_t highlightCapacity = 256;
    static constexpr std::size_t arrowCapacity     = 512;
    static constexpr std::size_t countCapacity     = 256;

    Buffer<BridgeCommands::HighlightCommand, highlightCapacity> highlights;
    Buffer<RecordedArrow, arrowCapacity>                        arrows;
    Buffer<BridgeCommands::CountCommand, countCapacity>         counts;

    double clockMs = 0.0;
};
