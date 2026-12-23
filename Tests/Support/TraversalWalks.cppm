export module SequenceTree.CoreTestSupport:TraversalWalks;

import SequenceTree.Core;
import std;

/*
    Traversal tests use walkPrimary, walkModulator and walkPreview to collect the node identifiers
    visited in a fixed number of steps. Each walk starts with independent counts, so tests can
    compare paths through the same graph under the built-in rule or a compiled script.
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
