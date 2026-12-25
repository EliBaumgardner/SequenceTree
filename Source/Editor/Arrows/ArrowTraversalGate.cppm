export module SequenceTree.Editor:ArrowTraversalGate;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

/*
    ArrowTraversalGate displays a switch for each voice that could follow an arrow. The patch
    records only the voices the user excludes, so newly added voices can follow existing paths by
    default.
*/

export class ArrowTraversalGate : public juce::Component
{
public:

    ArrowTraversalGate(KitUI::CustomLookAndFeel& lookAndFeel, GraphState& graphState, juce::UndoManager& undoManager, juce::ValueTree connection);

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int getIdealHeight() const;

    static constexpr int contentInset = KitUI::MenuFieldRow::edgeInset;

private:

    bool isTraversalEnabled(const TraversalInfo::Key& key) const;

    void collectTraversalKeys(GraphState& graphState, std::vector<TraversalInfo::Key>& keys);
    void displayTraversals   (const std::vector<TraversalInfo::Key>& keys);

    void setTraversalEnabled(const TraversalInfo::Key& key, bool enabled);
    void disableTraversal   (juce::ValueTree& disabled, const TraversalInfo::Key& key);

    struct TraversalRow
    {
        TraversalInfo::Key key;

        std::unique_ptr<KitUI::CaptionLabel> label;
        std::unique_ptr<KitUI::ToggleSwitch> toggle;
    };

    juce::UndoManager& undoManager;

    juce::ValueTree connection;

    std::vector<TraversalRow> rows;
};
