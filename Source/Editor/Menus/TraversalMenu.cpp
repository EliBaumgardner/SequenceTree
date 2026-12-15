#include "TraversalMenu.h"
#include "Processor/Document/Graph/GraphState.h"
#include "Processor/Document/Schema/TypedProperties.h"
#include "Processor/Document/Schema/ValueTreeIdentifiers.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Core/Model/NodeInfo.h"
#include "Editor/Canvas/Gestures/NotePreviewGestures.h"

TraversalMenu::TraversalMenu(NotePreviewGestures& notePreviewGestures, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager)
    : displayMenu        (undoManager),
      multiplierField    (undoManager),
      channelField       (undoManager),
      transposeField     (undoManager),
      velocityField      (undoManager),
      colourSelector     (colourPresets, undoManager),
      notePreviewGestures(notePreviewGestures),
      graphState         (graphState),
      undoManager        (undoManager)
{
    const juce::ValueTree traversalMap = graphState.traversals.map;

    configureFields();

    wireControls();

    addChildComponent(displayMenu);
    addChildComponent(multiplierField);
    addChildComponent(channelField);
    addChildComponent(transposeField);
    addChildComponent(velocityField);
    addChildComponent(colourLabel);
    addChildComponent(colourSelector);

    graphState.traversals.map.addListener(this);

    populateTraversalItems(traversalMap);
}

TraversalMenu::~TraversalMenu()
{
    graphState.traversals.map.removeListener(this);
}

void TraversalMenu::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

    const int barHeight = ArsNovaUI::Theme::barHeight;
    const int spacing   = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuSpacingRatio);

    if (! currentTraversalData.isValid()) {
        graphics.setColour(lookAndFeel.mutedTextColour);
        graphics.setFont(lookAndFeel.font(ArsNovaUI::Theme::FontStyle::Regular, ArsNovaUI::Theme::textHeight));
        graphics.drawFittedText("Shift + click the canvas to create a node", getLocalBounds().reduced(spacing), juce::Justification::centred, 2);

        return;
    }

    lookAndFeel.drawPane(graphics, getLocalBounds().toFloat());

    const float dividerTop   = static_cast<float>(barHeight);
    const float dividerWidth = static_cast<float>(getWidth());

    graphics.setColour(lookAndFeel.borderColour);
    graphics.fillRect(0.0f, dividerTop, dividerWidth, ArsNovaUI::Theme::borderThickness);

    for (const ArsNovaUI::LabeledEditor* field : { &multiplierField, &channelField, &transposeField, &velocityField }) {
        const juce::Rectangle<float> fieldBounds = field->getBounds().toFloat();

        const float rowDividerY = fieldBounds.getBottom() + spacing * 0.5f;

        const juce::Rectangle<float> rowDivider = fieldBounds.withY(rowDividerY).withHeight(ArsNovaUI::Theme::borderThickness);

        graphics.fillRect(rowDivider);
    }
}

void TraversalMenu::resized()
{
    const float textHeight = ArsNovaUI::Theme::textHeight;

    const juce::Font textFont = ArsNovaUI::CustomLookAndFeel::get(*this).font(ArsNovaUI::Theme::FontStyle::Regular, textHeight);

    const juce::String widestValue = juce::String(NodeInfo::maximumMidiPitch);

    const int barHeight      = ArsNovaUI::Theme::barHeight;
    const int spacing        = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuSpacingRatio);
    const int rowHeight      = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuRowHeightRatio);

    const int valueWidth     = juce::GlyphArrangement::getStringWidthInt(textFont, widestValue) + juce::roundToInt(ArsNovaUI::Theme::fieldTextInset) * 2;
    const int availableWidth = getWidth() - spacing * 2;

    int labelTextWidth = juce::GlyphArrangement::getStringWidthInt(textFont, colourLabel.getText());

    auto bounds  = getLocalBounds();
    auto barArea = bounds.removeFromTop(barHeight);

    for (ArsNovaUI::LabeledEditor* field : { &multiplierField, &channelField, &transposeField, &velocityField }) {
        const int fieldLabelWidth = juce::GlyphArrangement::getStringWidthInt(textFont, field->label.getText());

        labelTextWidth = juce::jmax(labelTextWidth, fieldLabelWidth);
    }

    const int narrowestContent = labelTextWidth + valueWidth;
    const int contentWidth     = juce::jlimit(narrowestContent, ArsNovaUI::Theme::menuContentWidth, availableWidth);
    const int labelWidth       = juce::jmax(labelTextWidth, contentWidth / 2);

    displayMenu.labelEditor.setFontHeight(textHeight);
    multiplierField.editor.setFontHeight(textHeight);
    channelField.editor.setFontHeight(textHeight);
    transposeField.editor.setFontHeight(textHeight);
    velocityField.editor.setFontHeight(textHeight);

    displayMenu.setBounds(barArea);

    bounds = bounds.reduced(spacing).withWidth(contentWidth);

    for (ArsNovaUI::LabeledEditor* field : { &multiplierField, &channelField, &transposeField, &velocityField }) {
        auto rowArea = bounds.removeFromTop(rowHeight);

        field->label.setFont(textFont);

        field->labelWidth = labelWidth;

        field->setBounds(rowArea);

        bounds.removeFromTop(spacing);
    }

    auto colourRow = bounds.removeFromTop(rowHeight);

    colourLabel.setFont(textFont);

    colourLabel.setBounds(colourRow.removeFromLeft(labelWidth));
    colourSelector.setBounds(colourRow);
}

void TraversalMenu::selectTraversal(int traversalId)
{
    juce::ValueTree traversalData = graphState.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, traversalId);

    const TraversalProperties traversal(traversalData);

    const juce::String colourString = traversal.colour;

    const auto bindWithDefault = [&traversalData](ArsNovaUI::ValueEditor& editor, const juce::Identifier& propertyId,
                                                  const juce::var& defaultValue) {
        if (!traversalData.hasProperty(propertyId)) {
            traversalData.setProperty(propertyId, defaultValue, nullptr);
        }

        editor.bindEditor(traversalData, propertyId);
    };

    if (!traversalData.isValid()) {
        return;
    }

    currentTraversalData     = traversalData;
    notePreviewGestures.traversalId = traversalId;

    for (juce::Component* content : getChildren()) {
        content->setVisible(true);
    }

    repaint();

    multiplierField.editor.bindEditor(traversalData, ValueTreeIdentifiers::TempoMultiplier);

    bindWithDefault(channelField.editor,   ValueTreeIdentifiers::TraversalChannel,   TraversalState::defaultChannel);
    bindWithDefault(transposeField.editor, ValueTreeIdentifiers::TraversalTranspose, TraversalState::defaultTranspose);
    bindWithDefault(velocityField.editor,  ValueTreeIdentifiers::TraversalVelocity,  TraversalState::defaultVelocity);

    if (colourString.isNotEmpty()) {
        colourSelector.colour = juce::Colour::fromString(colourString);
    }
    else {
        colourSelector.colour = juce::Colours::white;
    }

    colourSelector.repaint();

    displayMenu.setSelectedItem(traversalId);
}

int TraversalMenu::narrowestHeight() const
{
    const int barHeight     = ArsNovaUI::Theme::barHeight;
    const int spacing       = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuSpacingRatio);
    const int rowHeight     = juce::roundToInt(barHeight * ArsNovaUI::Theme::menuRowHeightRatio);

    const int fieldRowCount = 4;

    return barHeight + spacing * 2 + fieldRowCount * (rowHeight + spacing) + rowHeight;
}

void TraversalMenu::valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& child)
{
    if (child.getType() != ValueTreeIdentifiers::TraversalData) {
        return;
    }

    const TraversalProperties traversal(child);

    const int traversalId = traversal.traversalId;

    displayMenu.addItem(traversalId, "Traversal " + juce::String(traversalId));

    if (displayMenu.selectedLabel.isEmpty()) {
        selectTraversal(traversalId);
    }
}

void TraversalMenu::valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree& child, int)
{
    const juce::ValueTree remainingTraversal = graphState.traversals.map.getChildWithName(ValueTreeIdentifiers::TraversalData);

    const TraversalProperties removed(child);
    const TraversalProperties remaining(remainingTraversal);

    if (child.getType() != ValueTreeIdentifiers::TraversalData) {
        return;
    }

    displayMenu.removeItem(removed.traversalId);

    if (child != currentTraversalData) {
        return;
    }

    if (remainingTraversal.isValid()) {
        selectTraversal(remaining.traversalId);

        return;
    }

    currentTraversalData = juce::ValueTree();

    for (juce::Component* content : getChildren()) {
        content->setVisible(false);
    }

    repaint();
}

void TraversalMenu::populateTraversalItems(const juce::ValueTree& traversalMap)
{
    int firstTraversalId = -1;

    for (int traversalIndex = 0; traversalIndex < traversalMap.getNumChildren(); ++traversalIndex) {
        const juce::ValueTree traversalData = traversalMap.getChild(traversalIndex);

        if (traversalData.getType() != ValueTreeIdentifiers::TraversalData) {
            continue;
        }

        const TraversalProperties traversal(traversalData);

        const int traversalId = traversal.traversalId;

        displayMenu.addItem(traversalId, "Traversal " + juce::String(traversalId));

        if (firstTraversalId == -1) {
            firstTraversalId = traversalId;
        }
    }

    if (firstTraversalId != -1) {
        selectTraversal(firstTraversalId);
    }
}

void TraversalMenu::wireControls()
{
    colourSelector.onColourPicked = [this](juce::Colour pickedColour) {
        TraversalProperties traversal(currentTraversalData);

        traversal.colour.setValue(pickedColour.toString(), &this->undoManager);
    };

    displayMenu.onItemSelected = [this](int traversalId) { selectTraversal(traversalId); };
}

void TraversalMenu::configureFields()
{
    auto transposeFormat = std::make_unique<ArsNovaUI::NumberFormat>(TraversalInfo::Settings::minimumTranspose, TraversalInfo::Settings::maximumTranspose);

    displayMenu.labelEditor.autoFitText = false;
    displayMenu.look                    = ArsNovaUI::ItemSelector::Look::Header;
    transposeFormat->showsPositiveSign  = true;

    multiplierField.label.setText("Multiplier", juce::dontSendNotification);
    channelField.label.setText("Channel", juce::dontSendNotification);
    transposeField.label.setText("Transpose", juce::dontSendNotification);
    velocityField.label.setText("Velocity", juce::dontSendNotification);
    colourLabel.setText("Colour", juce::dontSendNotification);

    multiplierField.editor.backdrop = ArsNovaUI::ValueEditor::Backdrop::None;
    channelField.editor.backdrop    = ArsNovaUI::ValueEditor::Backdrop::None;
    transposeField.editor.backdrop  = ArsNovaUI::ValueEditor::Backdrop::None;
    velocityField.editor.backdrop   = ArsNovaUI::ValueEditor::Backdrop::None;

    multiplierField.editor.setFormat(std::make_unique<ArsNovaUI::NumberFormat>(TraversalInfo::Settings::minimumEditableTempoMultiplier, TraversalInfo::Settings::maximumTempoMultiplier,
                                                                               ArsNovaUI::ValueFormat::editableDecimalPlaces));
    channelField.editor.setFormat(std::make_unique<ArsNovaUI::NumberFormat>(NodeInfo::minimumMidiChannel, NodeInfo::maximumMidiChannel));
    transposeField.editor.setFormat(std::move(transposeFormat));
    velocityField.editor.setFormat(std::make_unique<ArsNovaUI::NumberFormat>(0.0, 1.0, ArsNovaUI::ValueFormat::editableDecimalPlaces));
}
