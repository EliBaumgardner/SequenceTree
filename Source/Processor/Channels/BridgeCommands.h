#pragma once

#include "Core/Script/ScriptFault.h"

#include <cstdint>

/*
    The messages the audio thread sends to the canvas, as plain structs: light or clear a node, move
    a traversal along an arrow or erase its trail, and show a node's count. Each traversal draws one
    trail for its notes and one for its modulators, and a trail is marked as coming from playback or
    from note preview so the arrow can draw the two differently. They have a header of their own so
    Arrow can use them without the whole bridge.

    Two more go to the rules window: a line a script printed, or a step of the walk when the window
    asks to follow playback, and a script fault with the lines that were running. A printed line's
    text travels in the bridge's text ring, and the command says where in the ring it starts and
    how long it is.
*/

namespace BridgeCommands
{
constexpr int primaryTrail(int runId)
{
    return runId * 2;
}

constexpr int modulatorTrail(int runId)
{
    return runId * 2 + 1;
}

constexpr int allTrails = -1;

enum class HighlightKind { Show, Hide, ClearEveryNode                  };
enum class ArrowKind     { Progress, Connection, TrailReset            };
enum class TrailSource   { Live, Preview                               };
enum class ConsoleKind   { Print, RunStarted, StepAdvanced, NotePlayed, TreeJumped, RunEnded };

struct HighlightCommand
{
    HighlightKind kind        = HighlightKind::Hide;

    int           nodeId      = 0;
    int           runId       = -1;
    int           traversalId = -1;
};

struct ArrowCommand
{
    ArrowKind   kind         = ArrowKind::Progress;

    int         parentNodeId = 0;
    int         childNodeId  = 0;
    int         durationMs   = 0;
    int         trailId      = -1;
    int         traversalId  = -1;
    int         elapsedMs    = 0;

    TrailSource source       = TrailSource::Live;
};

struct CountCommand
{
    int nodeId       = 0;
    int currentCount = 0;
    int countLimit   = 1;
};

struct ConsoleCommand
{
    ConsoleKind     kind      = ConsoleKind::Print;
    ScriptPrintKind printKind = ScriptPrintKind::Line;

    std::uint64_t scriptGeneration = 0;

    int runId       = -1;
    int traversalId = -1;
    int nodeId      = -1;
    int intValue    = 0;
    int textLength  = 0;

    std::uint64_t textStart = 0;
    std::uint64_t sequence  = 0;
};

struct RuntimeFaultCommand
{
    ScriptFault fault;

    int runId       = -1;
    int traversalId = -1;

    std::uint64_t sequence = 0;
};
}