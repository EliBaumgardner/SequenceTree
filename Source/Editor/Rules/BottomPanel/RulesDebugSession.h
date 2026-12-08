#pragma once

#include <juce_core/juce_core.h>

#include "Core/Script/RTScript.h"

#include <cstdint>
#include <deque>
#include <memory>

/*
    What the rules window remembers about the scripts playback has run, so the numbers that come
    back from the audio thread can be read as words and lines: a print's text is a number into the
    script's text table, and a fault names instructions by position. It keeps the debug tables of
    the last few published scripts, each with the rule it came from, because prints and faults of a
    script already replaced may still be on their way.

    RulesBottomPanel owns it, fills it each time a script is published and lends it to the panes.
*/

class RulesDebugSession
{
public:

    struct Entry;
    struct Frame;

    void remember(std::uint64_t generation, int ruleId, std::shared_ptr<const RTScript::DebugInfo> debugInfo);

    [[nodiscard]] const Entry* find(std::uint64_t generation) const;

    [[nodiscard]] Frame frameAt(std::uint64_t generation, int programCounter) const;

    [[nodiscard]] juce::String textAt(std::uint64_t generation, int literalIndex) const;

    struct Entry
    {
        std::shared_ptr<const RTScript::DebugInfo> debugInfo;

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
