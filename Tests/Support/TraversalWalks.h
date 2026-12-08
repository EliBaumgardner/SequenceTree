#pragma once

#include "Core/Model/GraphSnapshot.h"
#include "Core/Script/RTScript.h"
#include "Core/Traversal/TraversalRule.h"

#include <vector>

/*
    The walks the JUCE-free traversal tests run over a hand-built node map: a node traversal, a
    modulator walk and a note preview, each stepped a given number of times and returned as the
    ids it landed on, so a test compares two walks or checks one against the sequence it expects.

    Each walk gets its own row table of a fixed size, the way a traversal gets its rows from the
    pool, and may follow a compiled script in place of the built-in rule.
*/

constexpr int ownRowCapacity  = 1024;
constexpr int maxPreviewSteps = 64;

extern const char* const countingAdvanceSource;

std::vector<int> walkPrimary  (const GraphSnapshot::NodeMap& nodes, int rootId, int steps, const TraversalRule& rule, const RTScript* script = nullptr);
std::vector<int> walkModulator(const GraphSnapshot::NodeMap& nodes, int modulatorRootId, int steps, const RTScript* script = nullptr);
std::vector<int> walkPreview  (const GraphSnapshot::NodeMap& nodes, int startId, int alternativeId, int visitCount);

RTScript compileScript(const char* source);
