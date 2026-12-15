#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include "Core/Model/NodeInfo.h"
#include <ArsNovaUI/Menus/ColourSelector.h>
#include <ArsNovaUI/Canvas/NodeManager.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>

/*
    The panel that edits the node selected on the canvas: its colour, its limits, probability and
    repeat value, and its MIDI note's velocity, pitch and channel. It shows only the settings the
    selected node has - no note settings for a node without a note, no sub-loop limit for an
    alternative - and a hint when nothing is selected. Every edit is an undo step on the graph.

    EditorWorkspace owns it, and MenuArea shows it.
*/

class Node;
class GraphState;

class NodeMenu : public juce::Component, private ArsNovaUI::NodeManager::Listener
{
public:

    NodeMenu(ArsNovaUI::NodeManager& nodeManager, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager);
    ~NodeMenu() override;

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    int narrowestHeight() const;

private:

    void configureMenuControls();

    void nodeSelectionChanged(ArsNovaUI::CanvasNode* canvasNode, bool selected) override;
    void bindToNode          (const Node* node);

    enum class RowSource { NodeTree, SubLoop, MidiNote };

    struct LabeledRow
    {
        ArsNovaUI::LabeledEditor& field;
        juce::String              labelText;

        juce::Identifier          property;
        RowSource                 source;
        int                       minimum;
        int                       maximum;
        juce::String              prefix;
        juce::String              suffix;
    };

    GraphState&             graphState;
    juce::UndoManager&      undoManager;
    ArsNovaUI::NodeManager& nodeManager;

    ArsNovaUI::ColourSelector colourSelector;
    ArsNovaUI::CaptionLabel   colourLabel;

    int selectedNodeId = -1;

    ArsNovaUI::LabeledEditor countLimitField        { undoManager };
    ArsNovaUI::LabeledEditor repeatField            { undoManager };
    ArsNovaUI::LabeledEditor switchCountLimitField  { undoManager };
    ArsNovaUI::LabeledEditor subLoopCountLimitField { undoManager };
    ArsNovaUI::LabeledEditor probabilityField       { undoManager };
    ArsNovaUI::LabeledEditor velocityField          { undoManager };
    ArsNovaUI::LabeledEditor pitchField             { undoManager };
    ArsNovaUI::LabeledEditor channelField           { undoManager };

    std::array<LabeledRow, 8> labeledRows {{
        { countLimitField,        "CNT", ValueTreeIdentifiers::CountLimit,        RowSource::NodeTree, NodeInfo::minimumCountLimit,   NodeInfo::maximumCountLimit,   "",  ""  },
        { repeatField,            "RPT", ValueTreeIdentifiers::RepeatValue,       RowSource::NodeTree, NodeInfo::minimumRepeatValue,  NodeInfo::maximumRepeatValue,  "x", ""  },
        { switchCountLimitField,  "SW",  ValueTreeIdentifiers::SwitchCountLimit,  RowSource::NodeTree, NodeInfo::minimumCountLimit,   NodeInfo::maximumCountLimit,   "",  ""  },
        { subLoopCountLimitField, "SUB", ValueTreeIdentifiers::SubLoopCountLimit, RowSource::SubLoop,  NodeInfo::minimumCountLimit,   NodeInfo::maximumCountLimit,   "",  ""  },
        { probabilityField,       "PRB", ValueTreeIdentifiers::Probability,       RowSource::NodeTree, NodeInfo::minimumProbability,  NodeInfo::maximumProbability,  "",  "%" },
        { velocityField,          "VEL", ValueTreeIdentifiers::MidiVelocity,      RowSource::MidiNote, NodeInfo::minimumMidiVelocity, NodeInfo::maximumMidiVelocity, "",  ""  },
        { pitchField,             "PIT", ValueTreeIdentifiers::MidiPitch,         RowSource::MidiNote, NodeInfo::minimumMidiPitch,    NodeInfo::maximumMidiPitch,    "",  ""  },
        { channelField,           "CH",  ValueTreeIdentifiers::MidiChannel,       RowSource::MidiNote, NodeInfo::minimumMidiChannel,  NodeInfo::maximumMidiChannel,  "",  ""  }
    }};
};
