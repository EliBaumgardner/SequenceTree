export module SequenceTree.Processor:NoteDispatch;

import SequenceTree.Core;
import std;

import :BridgeCommands;

/*
    NoteDispatch describes one voice's step to the note schedulers and the graph display. It
    carries both the time until the voice moves on and the time the note sounds. A short note can
    therefore end while the canvas still shows the voice travelling towards the next node.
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
