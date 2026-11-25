#pragma once

/*
    The messages the audio thread sends to the canvas, as plain structs: light or clear a node, move
    a traversal along an arrow or erase its trail, and show a node's count. Each traversal draws one
    trail for its notes and one for its modulators, and a trail is marked as coming from playback or
    from note preview so the arrow can draw the two differently. They have a header of their own so
    Arrow can use them without the whole bridge.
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

enum class HighlightKind { Show, Hide, ClearEveryNode       };
enum class ArrowKind     { Progress, Connection, TrailReset };
enum class TrailSource   { Live, Preview                    };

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
}