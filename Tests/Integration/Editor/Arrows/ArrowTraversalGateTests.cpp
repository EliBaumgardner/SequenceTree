import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import "JuceKit/Catch2.h";
import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.EditorTestSupport;
import SequenceTree.Processor;
import std;

TEST_CASE("the arrow traversal gate shows a switch for every traversal in the graph", "[arrows]")
{
    GestureCanvas fixture;

    const TraversalInfo::Key addedTraversal { 3, 0 };

    const juce::String expectedLabel = "Traversal " + TraversalFlagFormat::describe(addedTraversal);

    juce::StringArray shownLabels;

    fixture.graph.traversals.addTraversalData(addedTraversal.typeId, JuceKit::Edit::untracked);

    ArrowTraversalGate gate(fixture.lookAndFeel, fixture.graph, fixture.processor.document.undoManager, {});

    for (juce::Component* child : gate.getChildren()) {
        if (auto* label = dynamic_cast<juce::Label*>(child)) {
            shownLabels.add(label->getText());
        }
    }

    CHECK(shownLabels.contains(expectedLabel));
}
