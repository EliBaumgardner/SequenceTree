export module SequenceTree.CoreTestSupport:TraversalWalks;

import SequenceTree.Core;
import std;

/*
    TraversalWalks records the sequence of nodes a voice reaches in a melody, modulator or
    preview. Each test walk starts with fresh counters. Comparing paths can reveal a wrong turn
    even when the two branches would produce identical MIDI notes.
*/

export constexpr int ownRowCapacity  = 1024;
export constexpr int maxPreviewSteps = 64;

constexpr int seedVisitsPerBlock = 256;

export extern const char* const countingAdvanceSource;

export using VisitedIds = std::vector<std::optional<int>>;

export std::optional<int> visitedId(std::optional<NodeInfo::Id> nodeId);

export VisitedIds walkPrimary  (const GraphSnapshot::NodeMap& nodes, int rootId, int steps, ScriptProgram* script = nullptr);
export VisitedIds walkModulator(const GraphSnapshot::NodeMap& nodes, int modulatorRootId, int steps, ScriptProgram* script = nullptr);
export VisitedIds walkPreview  (const GraphSnapshot::NodeMap& nodes, int startId, std::optional<int> alternativeId, int visitCount);
