module SequenceTree.Editor;

void RulesDebugSession::remember(std::uint64_t generation, std::optional<int> ruleId)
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

    std::optional<int> ruleId;

    if (entry != nullptr) {
        ruleId = entry->ruleId;
    }

    for (const ScriptFaultFrame& recorded : fault.frames) {
        frames.push_back({ juce::String(recorded.function.data()), ruleId, recorded.line });
    }

    return frames;
}
