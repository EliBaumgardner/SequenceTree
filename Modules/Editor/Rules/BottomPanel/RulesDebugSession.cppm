module;

#include <cstdint>
#include <deque>
#include <vector>

export module SequenceTree.Editor:RulesDebugSession;

import SequenceTree.Core;
import SequenceTree.Libraries;

/*
    RulesDebugSession associates each recently published script's generation number with its
    traversal rule. A fault can reach the editor after another script has replaced the one that
    failed. ErrorLogPane uses RulesDebugSession to locate the original rule and the source lines
    involved in the fault.
*/

class RulesDebugSession
{
public:

    struct Entry;
    struct Frame;

    void remember(std::uint64_t generation, int ruleId);

    [[nodiscard]] const Entry* find(std::uint64_t generation) const;

    [[nodiscard]] std::vector<Frame> framesOf(const ScriptFault& fault) const;

    struct Entry
    {
        std::uint64_t generation = 0;

        int ruleId = -1;
    };

    struct Frame
    {
        juce::String functionName;

        int ruleId = -1;
        int line   = 0;
    };

    static constexpr int capacity = 4;

    std::deque<Entry> entries;

    std::uint64_t liveGeneration = 0;
};
