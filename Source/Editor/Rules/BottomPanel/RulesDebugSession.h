#pragma once

#include <juce_core/juce_core.h>

#include "Core/Script/ScriptFault.h"

#include <cstdint>
#include <deque>
#include <vector>

/*
    What the rules window remembers about the scripts playback has run, so a fault that comes back
    from the audio thread can be placed in the rule it came from: a fault names only the number of
    the script that ran and, for each call it was in, the function and the line. It keeps that
    number with its rule for the last few published scripts, because faults of a script already
    replaced may still be on their way.

    RulesBottomPanel owns it, fills it each time a script is published and lends it to the panes.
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
