module;

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Libraries;

void RulesDebugSession::remember(std::uint64_t generation, int ruleId)
{
    const int entryCount = static_cast<int>(entries.size());

    liveGeneration = generation;

    if (find(generation) != nullptr) {
        return;
    }

    if (entryCount >= capacity) {
        entries.pop_front();
    }

    entries.push_back({ generation, ruleId });
}

const RulesDebugSession::Entry* RulesDebugSession::find(std::uint64_t generation) const
{
    for (const Entry& entry : entries) {
        if (entry.generation == generation) {
            return &entry;
        }
    }

    return nullptr;
}

std::vector<RulesDebugSession::Frame> RulesDebugSession::framesOf(const ScriptFault& fault) const
{
    const Entry* const entry = find(fault.scriptGeneration);

    std::vector<Frame> frames;

    int ruleId = -1;

    if (entry != nullptr) {
        ruleId = entry->ruleId;
    }

    for (int depth = 0; depth < fault.frameCount; ++depth) {
        const ScriptFaultFrame& recorded = fault.frames[static_cast<std::size_t>(depth)];

        frames.push_back({ juce::String(recorded.function.data()), ruleId, recorded.line });
    }

    return frames;
}
