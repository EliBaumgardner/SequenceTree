export module SequenceTree.Editor:RulesDebugSession;

import "JuceKit/JuceProcessor.h";
import SequenceTree.Core;
import std;

/*
    RulesDebugSession connects playback errors to the rule that produced them. It remembers which
    rule supplied each recent compiled version so the editor can locate the failing function even
    if the user has opened another tab.
*/

class RulesDebugSession
{
public:

    struct Entry;
    struct Frame;

    void remember(std::uint64_t generation, std::optional<int> ruleId);

    [[nodiscard]] const Entry* find(std::uint64_t generation) const;

    [[nodiscard]] std::vector<Frame> framesOf(const ScriptFault& fault) const;

    struct Entry
    {
        std::uint64_t generation = 0;

        std::optional<int> ruleId;
    };

    struct Frame
    {
        juce::String functionName;

        std::optional<int> ruleId;

        int line = 0;
    };

    static constexpr int capacity = 4;

    std::deque<Entry> entries;

    std::uint64_t liveGeneration = 0;
};
