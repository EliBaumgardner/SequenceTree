import "JuceKit/Catch2.h";
import "JuceKit/JuceProcessor.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

TEST_CASE("a new node gets an id no node has, also after the highest id is taken", "[graph]")
{
    GraphState saved;
    GraphState opened;

    const int highestId = saved.nodeIndex.highestId;

    const juce::ValueTree firstNode  = saved.addRootNode(JuceKit::Edit::untracked);
    const juce::ValueTree secondNode = saved.addRootNode(JuceKit::Edit::untracked);

    const int firstId = JuceKit::CanvasTree::idOf(firstNode);

    JuceKit::CanvasTree::setId(secondNode, highestId, JuceKit::Edit::untracked);

    opened.replaceState(saved.nodeMap, saved.traversals.map);

    const juce::ValueTree added = opened.addRootNode(JuceKit::Edit::untracked);

    CHECK(JuceKit::CanvasTree::idOf(added) == firstId + 1);
}
