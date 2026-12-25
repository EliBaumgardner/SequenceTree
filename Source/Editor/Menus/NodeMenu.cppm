export module SequenceTree.Editor:NodeMenu;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :FieldRanges;
import :Node;

/*
    NodeMenu lets the user change the musical settings of the node selected on the graph. The same
    loop field controls different parts of the sequence. At a root it limits passes through the
    whole tree. At a note within the tree it lets a phrase repeat without restarting the tree.
*/

export class NodeMenu : public juce::Component, private KitUI::NodeManager::Listener
{
public:

    NodeMenu(KitUI::NodeManager& nodeManager, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager);
    ~NodeMenu() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int narrowestHeight() const;

private:

    void nodeSelectionChanged(KitUI::CanvasNode* canvasNode, bool selected) override;

    void showNode(const Node& node);

    enum class RowSource { NodeTree, SubLoop, MidiNote };

    struct NumberRow
    {
        KitUI::ValueEditor editor;

        const char* caption;

        const juce::Identifier& property;

        RowSource source;

        const KitUI::NumberRange& range;
    };

    static constexpr int captionDivisor = 3;

    GraphState&         graphState;
    juce::UndoManager&  undoManager;
    KitUI::NodeManager& nodeManager;

    KitUI::PropertyPanel  panel;
    KitUI::ColourSelector colourSelector;

    std::array<NumberRow, 8> numberRows {{
        { KitUI::ValueEditor(undoManager), "CNT", ValueTreeIdentifiers::CountLimit,        RowSource::NodeTree, FieldRanges::countLimit },
        { KitUI::ValueEditor(undoManager), "RPT", ValueTreeIdentifiers::RepeatValue,       RowSource::NodeTree, FieldRanges::repeatValue },
        { KitUI::ValueEditor(undoManager), "SW",  ValueTreeIdentifiers::SwitchCountLimit,  RowSource::NodeTree, FieldRanges::switchCountLimit },
        { KitUI::ValueEditor(undoManager), "SUB", ValueTreeIdentifiers::SubLoopCountLimit, RowSource::SubLoop,  FieldRanges::subLoopCountLimit },
        { KitUI::ValueEditor(undoManager), "PRB", ValueTreeIdentifiers::Probability,       RowSource::NodeTree, FieldRanges::probability },
        { KitUI::ValueEditor(undoManager), "VEL", ValueTreeIdentifiers::MidiVelocity,      RowSource::MidiNote, FieldRanges::midiVelocity },
        { KitUI::ValueEditor(undoManager), "PIT", ValueTreeIdentifiers::MidiPitch,         RowSource::MidiNote, FieldRanges::midiPitch },
        { KitUI::ValueEditor(undoManager), "CH",  ValueTreeIdentifiers::MidiChannel,       RowSource::MidiNote, FieldRanges::midiChannel }
    }};

    std::optional<int> selectedNodeId {};
};
