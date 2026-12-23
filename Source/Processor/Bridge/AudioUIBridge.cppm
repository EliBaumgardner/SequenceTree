export module SequenceTree.Processor:AudioUIBridge;

import "Libraries/JuceProcessor.h";
import SequenceTree.Core;
import std;

import :BridgeCommands;
import :CommandFifo;
import :ConsoleTextRing;

/*
    AudioUIBridge carries playback information from the audio thread to the editor. The audio
    thread writes commands to fixed-size queues so playback can continue without waiting for the
    message thread to redraw the graph. Playback and note previews each write through their own
    BridgeWriter.

    AudioCommandDrainer reads node highlights, arrow progress and visit counts for NodeCanvas.
    RulesBottomPanel reads script output and faults for the rules window. PlaybackWarnings
    checks the flags that report playback problems.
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

    CommandFifo<BridgeCommands::HighlightCommand>                   highlights;
    CommandFifo<BridgeCommands::ArrowCommand, arrowCommandCapacity> arrows;
    CommandFifo<BridgeCommands::CountCommand>                       counts;

    CommandFifo<BridgeCommands::ConsoleCommand, consoleCapacity>    console;
    CommandFifo<BridgeCommands::RuntimeFaultCommand, faultCapacity> faults;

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
