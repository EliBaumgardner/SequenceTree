#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Traversal/TraversalLogic.h"
#include "Processor/Channels/BridgeCommands.h"

/*
    What is fixed about one note once the dispatcher has decided to play it: the node, the walk
    that plays it, when it starts, how long it lasts in the music and on the clock, how long it
    sounds, which its chord follows, and whether the canvas should show it as live playback or as
    a preview. The parts that sound its chord, start
    its cross root tree connections and draw its arrows all read the same record, so they agree on
    the note they are working from.

    It refers to the node and the walk rather than copying them, so it lives only while the
    dispatcher plays that note, on the audio thread.
*/

struct NoteDispatch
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
