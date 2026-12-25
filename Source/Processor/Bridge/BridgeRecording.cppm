export module SequenceTree.Processor:BridgeRecording;

import "JuceKit/InlineVector.h";
import SequenceTree.Core;
import std;

import :BridgeCommands;

/*
    BridgeRecording holds the graph display that playback reconstructs when the host jumps to
    another point in the song. It measures progress in song time. If the jump lands halfway
    between notes, the voice appears halfway along the arrow even when retracing the passage took
    only milliseconds.
*/

struct BridgeRecording
{
    struct RecordedArrow
    {
        BridgeCommands::ArrowCommand command;

        double recordedAtMs = 0.0;
    };

    static constexpr std::size_t highlightCapacity = 256;
    static constexpr std::size_t arrowCapacity     = 512;
    static constexpr std::size_t countCapacity     = 256;

    JuceKit::InlineVector<BridgeCommands::HighlightCommand, highlightCapacity> highlights;
    JuceKit::InlineVector<RecordedArrow, arrowCapacity>                        arrows;
    JuceKit::InlineVector<BridgeCommands::CountCommand, countCapacity>         counts;

    double clockMs = 0.0;
};
