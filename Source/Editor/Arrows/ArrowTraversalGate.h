#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>
#include <vector>

#include "Core/Model/TraversalInfo.h"
#include <ArsNovaUI/Buttons/ToggleSwitch.h>
#include <ArsNovaUI/Editors/LabeledEditor.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Menus/MenuFieldRow.h>

/*
    ArrowTraversalGate lets the user choose which traversals can follow one arrow. ArrowMenu opens
    the list of switches for that connection. Turning a switch off adds the traversal to the
    connection's disabled list in the saved graph. Playback treats an unlisted traversal as
    enabled.
*/

class GraphState;

class ArrowTraversalGate : public juce::Component
{
public:

    ArrowTraversalGate(ArsNovaUI::CustomLookAndFeel& lookAndFeel, GraphState& graphState, juce::UndoManager& undoManager, juce::ValueTree connection);

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int getIdealHeight() const;

    static constexpr int contentInset = ArsNovaUI::MenuFieldRow::edgeInset;

private:

    bool isTraversalEnabled(const TraversalInfo::Key& key) const;

    void collectTraversalKeys(GraphState& graphState, std::vector<TraversalInfo::Key>& keys);
    void displayTraversals   (const std::vector<TraversalInfo::Key>& keys);

    void setTraversalEnabled(const TraversalInfo::Key& key, bool enabled);
    void disableTraversal   (juce::ValueTree& disabled, const TraversalInfo::Key& key);

    struct TraversalRow
    {
        TraversalInfo::Key key;

        std::unique_ptr<ArsNovaUI::CaptionLabel> label;
        std::unique_ptr<ArsNovaUI::ToggleSwitch> toggle;
    };

    juce::UndoManager& undoManager;

    juce::ValueTree connection;

    std::vector<TraversalRow> rows;
};
