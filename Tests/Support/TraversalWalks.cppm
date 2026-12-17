module;

#include <cstddef>
#include <vector>

export module SequenceTree.CoreTestSupport:TraversalWalks;

import SequenceTree.Core;

/*
    Traversal tests use walkPrimary, walkModulator and walkPreview to collect the node identifiers
    visited in a fixed number of steps. Each walk starts with independent counts, so tests can
    compare paths through the same graph under the built-in rule or a compiled script.
*/

export constexpr int ownRowCapacity  = 1024;
export constexpr int maxPreviewSteps = 64;

export extern const char* const countingAdvanceSource;

export std::vector<int> walkPrimary  (const GraphSnapshot::NodeMap& nodes, int rootId, int steps, ScriptProgram* script = nullptr);
export std::vector<int> walkModulator(const GraphSnapshot::NodeMap& nodes, int modulatorRootId, int steps, ScriptProgram* script = nullptr);
export std::vector<int> walkPreview  (const GraphSnapshot::NodeMap& nodes, int startId, int alternativeId, int visitCount);
