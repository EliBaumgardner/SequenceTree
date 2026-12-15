#include "ArrowTraversalGate.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Editor/Nodes/TraversalFlagFormat.h"

#include <algorithm>

ArrowTraversalGate::ArrowTraversalGate(ArsNovaUI::CustomLookAndFeel& lookAndFeel, GraphState& graphState, juce::UndoManager& undoManager, juce::ValueTree connection)
    : undoManager(undoManager),
      connection (connection)
{
    std::vector<TraversalInfo::Key> keys;

    setLookAndFeel(&lookAndFeel);

    collectTraversalKeys(graphState, keys);

    displayTraversals(keys);
}

void ArrowTraversalGate::paint(juce::Graphics& graphics)
{
    const ArsNovaUI::Theme& theme = ArsNovaUI::CustomLookAndFeel::get(*this);

    graphics.fillAll(theme.popupMenuColour);

    graphics.setColour(theme.popupMenuBorderColour);
    graphics.drawRect(getLocalBounds(), 1);
}

void ArrowTraversalGate::resized()
{
    auto bounds = getLocalBounds().reduced(contentInset);

    for (auto& row : rows) {
        juce::Rectangle<int> rowArea = bounds.removeFromTop(ArsNovaUI::Theme::popupMenuItemHeight);

        const juce::Rectangle<int> controlArea = rowArea.removeFromRight(ArsNovaUI::MenuFieldRow::controlWidth);
        const juce::Rectangle<int> toggleArea  = controlArea.withSizeKeepingCentre(ArsNovaUI::MenuFieldRow::controlWidth, ArsNovaUI::MenuFieldRow::controlHeight);

        row.toggle->setBounds(toggleArea);
        row.label->setBounds(rowArea);
    }
}

int ArrowTraversalGate::getIdealHeight() const
{
    const int rowCount  = static_cast<int>(rows.size());
    const int shownRows = juce::jmax(1, rowCount);

    return contentInset * 2 + ArsNovaUI::Theme::popupMenuItemHeight * shownRows;
}

bool ArrowTraversalGate::isTraversalEnabled(const TraversalInfo::Key& key) const
{
    const juce::ValueTree disabled = connection.getChildWithName(ValueTreeIdentifiers::DisabledTraversalIds);

    if (!disabled.isValid()) {
        return true;
    }

    return !TraversalState::findReference(disabled, key).isValid();
}

void ArrowTraversalGate::collectTraversalKeys(GraphState& graphState, std::vector<TraversalInfo::Key>& keys)
{
    const juce::ValueTree traversalMap = graphState.traversals.map;

    for (int traversalIndex = 0; traversalIndex < traversalMap.getNumChildren(); ++traversalIndex) {
        const juce::ValueTree traversalData = traversalMap.getChild(traversalIndex);

        const TraversalProperties traversal(traversalData);

        if (traversalData.getType() != ValueTreeIdentifiers::TraversalData) {
            continue;
        }

        keys.push_back({ traversal.traversalId, 0 });
    }

    graphState.traversals.collectKeys(keys);

    std::ranges::sort(keys);
}

void ArrowTraversalGate::displayTraversals(const std::vector<TraversalInfo::Key>& keys)
{
    for (const TraversalInfo::Key& key : keys) {
        TraversalRow row;

        row.key          = key;
        row.label        = std::make_unique<ArsNovaUI::CaptionLabel>();
        row.toggle       = std::make_unique<ArsNovaUI::ToggleSwitch>();
        row.toggle->isOn = isTraversalEnabled(key);

        row.toggle->onToggle = [this, key](bool enabled) {
            setTraversalEnabled(key, enabled);
        };

        row.label->fontHeight = ArsNovaUI::Theme::labelFontHeight;
        row.label->setText("Traversal " + TraversalFlagFormat::describe(key), juce::dontSendNotification);

        addAndMakeVisible(row.label.get());
        addAndMakeVisible(row.toggle.get());

        rows.push_back(std::move(row));
    }
}

void ArrowTraversalGate::setTraversalEnabled(const TraversalInfo::Key& key, bool enabled)
{
    juce::ValueTree disabled = connection.getChildWithName(ValueTreeIdentifiers::DisabledTraversalIds);

    if (!connection.isValid()) {
        return;
    }

    undoManager.beginNewTransaction();

    if (enabled) {
        if (!disabled.isValid()) {
            return;
        }

        const juce::ValueTree entry = TraversalState::findReference(disabled, key);

        if (entry.isValid()) {
            disabled.removeChild(entry, &undoManager);
        }
    }
    else {
        disableTraversal(disabled, key);
    }
}

void ArrowTraversalGate::disableTraversal(juce::ValueTree& disabled, const TraversalInfo::Key& key)
{
    if (! disabled.isValid()) {
        disabled = juce::ValueTree(ValueTreeIdentifiers::DisabledTraversalIds);

        connection.addChild(disabled, -1, &undoManager);
    }

    if (! TraversalState::findReference(disabled, key).isValid()) {
        juce::ValueTree entry { ValueTreeIdentifiers::TraversalId };

        TraversalReferenceProperties reference(entry);

        reference.traversalId      .setValue(key.typeId,   &undoManager);
        reference.traversalInstance.setValue(key.instance, &undoManager);

        disabled.addChild(entry, -1, &undoManager);
    }
}
