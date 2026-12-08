#include "RulesDebugSession.h"

#include <algorithm>
#include <cstddef>
#include <utility>

void RulesDebugSession::remember(std::uint64_t generation, int ruleId, std::shared_ptr<const RTScript::DebugInfo> debugInfo)
{
    const int entryCount = static_cast<int>(entries.size());

    liveGeneration = generation;

    if (find(generation) != nullptr) {
        return;
    }

    if (entryCount >= capacity) {
        entries.pop_front();
    }

    entries.push_back({ std::move(debugInfo), generation, ruleId });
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

RulesDebugSession::Frame RulesDebugSession::frameAt(std::uint64_t generation, int programCounter) const
{
    const Entry* const entry = find(generation);

    Frame frame;

    if (entry == nullptr || entry->debugInfo == nullptr || programCounter < 0) {
        return frame;
    }

    const RTScript::DebugInfo& debugInfo = *entry->debugInfo;

    const std::size_t instructionIndex = static_cast<std::size_t>(programCounter);
    const std::size_t functionCount    = std::min(debugInfo.functionEntries.size(), debugInfo.functionNames.size());

    frame.ruleId = entry->ruleId;

    if (instructionIndex < debugInfo.instructionLines.size()) {
        frame.line = debugInfo.instructionLines[instructionIndex];
    }

    for (std::size_t function = 0; function < functionCount && debugInfo.functionEntries[function] <= programCounter; ++function) {
        frame.functionName = juce::String(debugInfo.functionNames[function]);
    }

    return frame;
}

juce::String RulesDebugSession::textAt(std::uint64_t generation, int literalIndex) const
{
    const Entry* const entry = find(generation);

    if (entry == nullptr || entry->debugInfo == nullptr || literalIndex < 0) {
        return "?";
    }

    const std::size_t index = static_cast<std::size_t>(literalIndex);

    if (index >= entry->debugInfo->stringLiterals.size()) {
        return "?";
    }

    return juce::String(entry->debugInfo->stringLiterals[index]);
}
