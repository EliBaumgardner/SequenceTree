export module SequenceTree.Processor:AudioUIBridge;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

import :BridgeCommands;

import :ConsoleTextRing;

/*
    AudioUIBridge carries playback updates from the audio thread to the editor without making
    playback wait for an open window. If a queue fills, the audio thread drops updates for that
    queue. Separate queues keep heavy script output from displacing note highlights.
*/

export class AudioUIBridge
{
public:

    bool hasPendingCommands() const
    {
        return highlights.hasPending()
        || arrows.hasPending()
        || counts.hasPending();
    }

    static constexpr int consoleCapacity      = 1024;
    static constexpr int faultCapacity        = 128;
    static constexpr int arrowCommandCapacity = 1024;

    JuceKit::CommandFifo<BridgeCommands::HighlightCommand>                   highlights;
    JuceKit::CommandFifo<BridgeCommands::ArrowCommand, arrowCommandCapacity> arrows;
    JuceKit::CommandFifo<BridgeCommands::CountCommand>                       counts;

    JuceKit::CommandFifo<BridgeCommands::ConsoleCommand, consoleCapacity>    console;
    JuceKit::CommandFifo<BridgeCommands::RuntimeFaultCommand, faultCapacity> faults;

    ConsoleTextRing consoleText;

    std::atomic<bool> notesDropped      { false };
    std::atomic<bool> traversalsDropped { false };
    std::atomic<bool> eventsDeferred    { false };
    std::atomic<bool> flagStartsRushed  { false };
    std::atomic<bool> visitCountsLost   { false };
    std::atomic<bool> previewCountsLost { false };

    std::atomic<bool> consoleNotesDropped     { false };
    std::atomic<bool> consoleEventsDeferred   { false };
    std::atomic<bool> consoleFlagStartsRushed { false };

    std::atomic<bool> runtimeTraceEnabled { false };

    std::uint64_t audioSequence = 0;
};
