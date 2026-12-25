export module SequenceTree.Processor:DocumentSchema;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import std;

/*
    DocumentSchema defines how new nodes get their initial and inherited values and how changes to
    the patch reach playback. A pitch change requires fresh node data, while a new arrow interval
    requires only a timing update. A saved setting missing from these rules can stay inaudible
    until a later rebuild.
*/

export class DocumentSchema
{
public:

    enum class PlaybackUpdate;

    static PlaybackUpdate playbackUpdateOf(const juce::Identifier& identifier);

    static const juce::Identifier& treeOf(NodeInfo::Kind kind);

    static void setInitialValues(juce::ValueTree node, JuceKit::Edit edit);
    static void inheritValues   (const juce::ValueTree& parent, juce::ValueTree child, JuceKit::Edit edit);

    template <typename Number>
    static void loadNumber(const juce::CachedValue<Number>& property, Number minimum, Number maximum, Number& value)
    {
        const Number stored = property.get();

        if (std::isfinite(stored)) {
            value = std::clamp(stored, minimum, maximum);
        }
    }

    template <typename Choice>
    static void loadChoice(const juce::CachedValue<int>& property, Choice lastChoice, Choice& value)
    {
        const int stored = property.get();

        if (stored >= 0 && stored <= std::to_underlying(lastChoice)) {
            value = static_cast<Choice>(stored);
        }
    }

    template <typename Stored>
    static void fillMissing(juce::CachedValue<Stored>& property, JuceKit::Edit edit)
    {
        if (property.isUsingDefault()) {
            property.setValue(property.getDefault(), edit);
        }
    }

    enum class PlaybackUpdate { None, RebuildGraph, RefreshDurations, RefreshTraversal };

    struct NodeRow
    {
        const juce::Identifier& identifier;

        int initialValue = 0;

        bool isInheritedByChild = false;
    };

    struct PlaybackRow
    {
        const juce::Identifier& identifier;

        PlaybackUpdate update;
    };

    static const std::array<NodeRow, 6>      nodeRows;
    static const std::array<PlaybackRow, 31> playbackRows;
};
