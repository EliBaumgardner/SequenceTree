export module SequenceTree.Processor:BridgeCommands;

import SequenceTree.Core;
import std;

/*
    BridgeCommands defines the messages that playback sends through AudioUIBridge.
    AudioCommandDrainer uses the node and arrow messages to display progress on NodeCanvas. The
    source of each trail distinguishes normal playback from a note preview.

    RulesBottomPanel receives script output and faults. A ConsoleCommand identifies where to read
    the text of a printed line in ConsoleTextRing.

    The audio thread writes these messages into fixed-size queues and the message thread reads
    them, so each one is a plain value that holds no memory of its own.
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

struct DanglingArrow
{
    std::size_t index = 0;

    bool operator==(const DanglingArrow&) const = default;
};

using ArrowTarget = std::variant<NodeInfo::Id, DanglingArrow>;

enum class HighlightKind { Show, Hide, ClearEveryNode                         };
enum class ArrowKind     { Progress, Connection, TrailReset, EveryTrailReset  };
enum class TrailSource   { Live, Preview                               };
enum class ConsoleKind   { Print, RunStarted, StepAdvanced, NotePlayed, TreeJumped, RunEnded };

struct HighlightCommand
{
    HighlightKind kind = HighlightKind::Hide;

    NodeInfo::Id nodeId {};

    std::optional<int> runId {};
    std::optional<int> traversalId {};
};

struct ArrowCommand
{
    ArrowKind kind = ArrowKind::Progress;

    NodeInfo::Id parentNodeId {};
    ArrowTarget  target {};

    int durationMs = 0;
    int trailId    = 0;

    std::optional<int> traversalId {};

    int elapsedMs = 0;

    TrailSource source = TrailSource::Live;
};

struct CountCommand
{
    NodeInfo::Id nodeId {};

    int currentCount = 0;
    int countLimit   = 1;
};

struct ConsoleCommand
{
    ConsoleKind     kind      = ConsoleKind::Print;
    ScriptPrintKind printKind = ScriptPrintKind::Line;

    std::uint64_t scriptGeneration = 0;

    std::optional<int>          runId {};
    std::optional<int>          traversalId {};
    std::optional<NodeInfo::Id> nodeId {};

    int intValue   = 0;
    int textLength = 0;

    std::uint64_t textStart = 0;
    std::uint64_t sequence  = 0;
};

struct RuntimeFaultCommand
{
    ScriptFault fault;

    std::optional<int> runId {};
    std::optional<int> traversalId {};

    std::uint64_t sequence = 0;
};
}