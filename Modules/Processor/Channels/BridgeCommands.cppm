export module SequenceTree.Processor:BridgeCommands;

import SequenceTree.Core;
import SequenceTree.Standard;

/*
    BridgeCommands defines the messages that playback sends through AudioUIBridge.
    AudioCommandDrainer uses the node and arrow messages to display progress on NodeCanvas. The
    source of each trail distinguishes normal playback from a note preview.

    RulesBottomPanel receives script output and faults. A ConsoleCommand identifies where to read
    the text of a printed line in ConsoleTextRing.
*/

export namespace BridgeCommands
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