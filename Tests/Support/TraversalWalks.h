#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Script/ScriptProgram.h"
#include "Core/Traversal/Choice/TraversalRule.h"

#include <memory>
#include <vector>

/*
    Traversal tests use walkPrimary, walkModulator and walkPreview to collect the node identifiers
    visited in a fixed number of steps. Each walk starts with independent counts, so tests can
    compare paths through the same graph under the built-in rule or a compiled script.
*/

constexpr int ownRowCapacity  = 1024;
constexpr int maxPreviewSteps = 64;

extern const char* const countingAdvanceSource;

std::vector<int> walkPrimary  (const GraphSnapshot::NodeMap& nodes, int rootId, int steps, ScriptProgram* script = nullptr);
std::vector<int> walkModulator(const GraphSnapshot::NodeMap& nodes, int modulatorRootId, int steps, ScriptProgram* script = nullptr);
std::vector<int> walkPreview  (const GraphSnapshot::NodeMap& nodes, int startId, int alternativeId, int visitCount);
