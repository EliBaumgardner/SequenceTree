#pragma once

#include "Core/Model/OrnamentInfo.h"

#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>

#include <vector>

/*
    The editing rules of an ornament's figure, as functions on the ornament's saved tree. They add,
    move and remove the figure's notes, mark the host note, set the loose arrow that gives the last
    note its length, and publish: a figure can be published once it has a host, more than one note
    and some length, and publishing copies the draft as the version playback uses. They also turn a
    figure into the steps playback plays, by following the chain from its first note, and say
    whether an ornament is a draft, published, or has changes not yet published.

    The ornament editor calls them, each change going to the caller's undo history, and the audio
    model reads the steps.
*/

enum class OrnamentStatus { Draft, Published, ChangesPending };

class OrnamentFigure
{
public:

    static void setNodePosition(juce::ValueTree ornament, int nodeId, juce::Point<int> position, juce::UndoManager* undoManager);
    static void removeNode     (juce::ValueTree ornament, int nodeId, juce::UndoManager* undoManager);
    static void toggleHost     (juce::ValueTree ornament, int nodeId, juce::UndoManager* undoManager);

    static void addDanglingArrow   (juce::ValueTree ornament, int nodeId, juce::Point<int> tipOffset, juce::UndoManager* undoManager);
    static void removeDanglingArrow(juce::ValueTree ornament, juce::UndoManager* undoManager);
    static void setLastNodeLength  (juce::ValueTree ornament, juce::Point<int> tipOffset, juce::UndoManager* undoManager);

    static void publish(juce::ValueTree ornament, juce::UndoManager* undoManager);

    static juce::ValueTree addNode(juce::ValueTree ornament, int parentNodeId, juce::Point<int> position, juce::UndoManager* undoManager);

    static bool                      isPublishable(const juce::ValueTree& ornament);
    static std::vector<OrnamentInfo::Step> steps        (const juce::ValueTree& figure);

    static OrnamentStatus            statusOf     (const juce::ValueTree& ornament);

    static constexpr int maximumOffset          = 48;
    static constexpr int defaultVelocityPercent = 100;
    static constexpr int maximumVelocityPercent = 200;
    static constexpr int noHostId               = -1;

private:

    static void walkChain(juce::ValueTree node, const juce::ValueTree& figure, int hostId, std::vector<OrnamentInfo::Step>& steps);
};
