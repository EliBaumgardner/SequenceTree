export module SequenceTree.Processor:NoteDispatch;

import SequenceTree.Core;
import std;

import :BridgeCommands;

/*
    NoteDispatch describes one note as TraversalDispatcher starts it. ChordScheduler uses the
    sounding duration to time the other notes in the chord. CrossRootScheduler uses the starting
    sample to time connections to other trees. TraversalDisplay uses the duration in milliseconds
    to animate the arrow on the canvas.

    A NoteDispatch lives on the audio thread for one call of the dispatcher, because it refers to
    the current node and traversal without keeping them.
*/

export struct NoteDispatch
{
    const GraphSnapshot::Node& node;

    TraversalLogic& traversal;

    int runId = -1;

    double duration         = 0.0;
    double soundingDuration = 0.0;

    int wallClockMs = 0;
    int typeId      = -1;

    double sample          = 0.0;
    double tempoMultiplier = 1.0;

    BridgeCommands::TrailSource source = BridgeCommands::TrailSource::Live;
};
