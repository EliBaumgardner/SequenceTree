export module SequenceTree.Editor:NodePropertyEditors;

import "Libraries/JuceInterface.h";
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :Node;

/*
    NodePropertyEditors displays the numeric settings for the node selected in NodeMenu.
    Each row binds its editor to a property on the node or its MIDI note. The menu supplies
    the document's undo manager so edits can be undone with other graph changes.

    showNode hides the MIDI rows when there is no note and hides the SUB row when the node points
    to its parent. On a root the SUB row edits the loop limit of the whole tree, and on any other
    node the sub-loop count. Only visible rows take up space below the colour selector.
*/

class NodePropertyEditors : public juce::Component
{
public:

    explicit NodePropertyEditors(juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;

    void showNode  (const Node& node);
    void layoutRows(const juce::Font& font, int labelWidth, int rowHeight, int spacing);

    int widestLabel(const juce::Font& font) const;

    static constexpr int rowCount = 8;

private:

    enum class RowSource { NodeTree, SubLoop, MidiNote };

    struct LabeledRow
    {
        KitUI::LabeledEditor field;

        juce::String labelText;

        juce::Identifier property;
        RowSource        source;

        int minimum;
        int maximum;

        juce::String prefix;
        juce::String suffix;
    };

    juce::UndoManager& undoManager;

    std::array<LabeledRow, rowCount> rows {{
        { KitUI::LabeledEditor(undoManager), "CNT", ValueTreeIdentifiers::CountLimit,            RowSource::NodeTree, NodeInfo::minimumCountLimit,   NodeInfo::maximumCountLimit,   "",  ""  },
        { KitUI::LabeledEditor(undoManager), "RPT", ValueTreeIdentifiers::RepeatValue,           RowSource::NodeTree, NodeInfo::minimumRepeatValue,  NodeInfo::maximumRepeatValue,  "x", ""  },
        { KitUI::LabeledEditor(undoManager), "SW",      ValueTreeIdentifiers::SwitchCountLimit,  RowSource::NodeTree, NodeInfo::minimumCountLimit,   NodeInfo::maximumCountLimit,   "",  ""  },
        { KitUI::LabeledEditor(undoManager), "SUB", ValueTreeIdentifiers::SubLoopCountLimit, RowSource::SubLoop,      NodeInfo::minimumSubLoopLimit, NodeInfo::maximumSubLoopLimit, "",  ""  },
        { KitUI::LabeledEditor(undoManager), "PRB", ValueTreeIdentifiers::Probability,           RowSource::NodeTree, NodeInfo::minimumProbability,  NodeInfo::maximumProbability,  "",  "%" },
        { KitUI::LabeledEditor(undoManager), "VEL", ValueTreeIdentifiers::MidiVelocity,          RowSource::MidiNote, NodeInfo::minimumMidiVelocity, NodeInfo::maximumMidiVelocity, "",  ""  },
        { KitUI::LabeledEditor(undoManager), "PIT", ValueTreeIdentifiers::MidiPitch,             RowSource::MidiNote, NodeInfo::minimumMidiPitch,    NodeInfo::maximumMidiPitch,    "",  ""  },
        { KitUI::LabeledEditor(undoManager), "CH",      ValueTreeIdentifiers::MidiChannel,       RowSource::MidiNote, NodeInfo::minimumMidiChannel,  NodeInfo::maximumMidiChannel,  "",  ""  }
    }};
};
