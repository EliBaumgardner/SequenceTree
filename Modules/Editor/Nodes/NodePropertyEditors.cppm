module;

#include <array>
#include <cstddef>

export module SequenceTree.Editor:NodePropertyEditors;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

import :Node;

/*
    NodePropertyEditors displays the numeric settings for the node selected in NodeMenu.
    Each row binds its editor to a property on the node or its MIDI note. The menu supplies
    the document's undo manager so edits can be undone with other graph changes.

    showNode hides the MIDI rows when there is no note and hides the subloop limit when the
    node points to its parent. Only visible rows take up space below the colour selector.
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
        ArsNovaUI::LabeledEditor field;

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
        { ArsNovaUI::LabeledEditor(undoManager), "CNT", ValueTreeIdentifiers::CountLimit,        RowSource::NodeTree, NodeInfo::minimumCountLimit,   NodeInfo::maximumCountLimit,   "",  ""  },
        { ArsNovaUI::LabeledEditor(undoManager), "RPT", ValueTreeIdentifiers::RepeatValue,       RowSource::NodeTree, NodeInfo::minimumRepeatValue,  NodeInfo::maximumRepeatValue,  "x", ""  },
        { ArsNovaUI::LabeledEditor(undoManager), "SW",  ValueTreeIdentifiers::SwitchCountLimit,  RowSource::NodeTree, NodeInfo::minimumCountLimit,   NodeInfo::maximumCountLimit,   "",  ""  },
        { ArsNovaUI::LabeledEditor(undoManager), "SUB", ValueTreeIdentifiers::SubLoopCountLimit, RowSource::SubLoop,  NodeInfo::minimumCountLimit,   NodeInfo::maximumCountLimit,   "",  ""  },
        { ArsNovaUI::LabeledEditor(undoManager), "PRB", ValueTreeIdentifiers::Probability,       RowSource::NodeTree, NodeInfo::minimumProbability,  NodeInfo::maximumProbability,  "",  "%" },
        { ArsNovaUI::LabeledEditor(undoManager), "VEL", ValueTreeIdentifiers::MidiVelocity,      RowSource::MidiNote, NodeInfo::minimumMidiVelocity, NodeInfo::maximumMidiVelocity, "",  ""  },
        { ArsNovaUI::LabeledEditor(undoManager), "PIT", ValueTreeIdentifiers::MidiPitch,         RowSource::MidiNote, NodeInfo::minimumMidiPitch,    NodeInfo::maximumMidiPitch,    "",  ""  },
        { ArsNovaUI::LabeledEditor(undoManager), "CH",  ValueTreeIdentifiers::MidiChannel,       RowSource::MidiNote, NodeInfo::minimumMidiChannel,  NodeInfo::maximumMidiChannel,  "",  ""  }
    }};
};
