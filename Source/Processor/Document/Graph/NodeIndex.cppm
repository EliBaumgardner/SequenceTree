export module SequenceTree.Processor:NodeIndex;

import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import std;

/*
    NodeIndex finds graph nodes by identifier and tracks which nodes point to each one. The patch
    stores arrows where they start, so this reverse lookup lets a drag update incoming arrows
    without searching the whole graph. The index follows document changes, including paste and
    undo.
*/

class NodeIndex : private juce::ValueTree::Listener
{
public:

    explicit NodeIndex(juce::ValueTree& nodes);

    juce::ValueTree find(int nodeId) const;

    std::span<const int> parentsOf(int nodeId) const;

    [[nodiscard]] int allocateId();

    void continueFromHighestId();

    static constexpr int lowestId  = 1;
    static constexpr int highestId = std::numeric_limits<int>::max() - 1;

    std::unordered_map<int, std::vector<int>> parentIdsOf;

private:

    void valueTreeChildAdded  (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int childIndex) override;

    void linkParent  (int parentId, int childId);
    void unlinkParent(int parentId, int childId);

    juce::ValueTree& nodes;

    std::unordered_map<int, juce::ValueTree> nodesById;

    int lastAllocatedId = 0;

    JuceKit::TreeWatcher watcher { *this, nodes };
};
