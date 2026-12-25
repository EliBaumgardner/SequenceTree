module SequenceTree.Editor;

TraversalMenu::TraversalMenu(NotePreviewGestures& notePreviewGestures, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager)
    : displayMenu        (undoManager),
      multiplierEditor   (undoManager),
      channelEditor      (undoManager),
      transposeEditor    (undoManager),
      velocityEditor     (undoManager),
      colourSelector     (colourPresets, undoManager),
      notePreviewGestures(notePreviewGestures),
      graphState         (graphState),
      undoManager        (undoManager)
{
    const juce::ValueTree traversalMap = graphState.traversals.map;

    addSettingRows();

    wireControls();

    addChildComponent(displayMenu);
    addChildComponent(panel);

    populateTraversalItems(traversalMap);
}

void TraversalMenu::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const float dividerTop   = static_cast<float>(KitUI::Theme::barHeight);
    const float dividerWidth = static_cast<float>(getWidth());

    if (! currentTraversalData.isValid()) {
        graphics.setColour(lookAndFeel.mutedTextColour);
        graphics.setFont(lookAndFeel.font(KitUI::Theme::FontStyle::Regular, KitUI::Theme::textHeight));
        graphics.drawFittedText("Shift + click the canvas to create a node", getLocalBounds().reduced(KitUI::PropertyPanel::rowInset), juce::Justification::centred, 2);

        return;
    }

    lookAndFeel.drawPane(graphics, getLocalBounds().toFloat());

    graphics.setColour(lookAndFeel.borderColour);
    graphics.fillRect(0.0f, dividerTop, dividerWidth, KitUI::Theme::borderThickness);
}

void TraversalMenu::resized()
{
    juce::Rectangle<int> bounds = getLocalBounds();

    displayMenu.labelEditor.setFontHeight(KitUI::Theme::textHeight);

    displayMenu.setBounds(bounds.removeFromTop(KitUI::Theme::barHeight));

    bounds.reduce(KitUI::PropertyPanel::rowInset, KitUI::PropertyPanel::rowInset);

    const int contentWidth = panel.contentWidthFor(bounds.getWidth());

    panel.setBounds(bounds.withWidth(contentWidth));
}
void TraversalMenu::selectTraversal(int traversalId)
{
    juce::ValueTree traversalData = graphState.traversals.map.getChildWithProperty(ValueTreeIdentifiers::TraversalId, traversalId);

    const TraversalProperties traversal(traversalData);

    const juce::String colourString = traversal.colour;

    if (!traversalData.isValid()) {
        return;
    }

    currentTraversalData     = traversalData;
    notePreviewGestures.traversalId = traversalId;

    for (juce::Component* content : getChildren()) {
        content->setVisible(true);
    }

    repaint();

    multiplierEditor.bindEditor(traversalData, ValueTreeIdentifiers::TempoMultiplier);
    channelEditor.bindEditor(traversalData, ValueTreeIdentifiers::TraversalChannel);
    transposeEditor.bindEditor(traversalData, ValueTreeIdentifiers::TraversalTranspose);
    velocityEditor.bindEditor(traversalData, ValueTreeIdentifiers::TraversalVelocity);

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
    return KitUI::Theme::barHeight + KitUI::PropertyPanel::rowInset * 2 + panel.fullHeight();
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
    std::optional<int> firstTraversalId;

    for (int traversalIndex = 0; traversalIndex < traversalMap.getNumChildren(); ++traversalIndex) {
        const juce::ValueTree traversalData = traversalMap.getChild(traversalIndex);

        if (traversalData.getType() != ValueTreeIdentifiers::TraversalData) {
            continue;
        }

        const TraversalProperties traversal(traversalData);

        const int traversalId = traversal.traversalId;

        displayMenu.addItem(traversalId, "Traversal " + juce::String(traversalId));

        if (! firstTraversalId.has_value()) {
            firstTraversalId = traversalId;
        }
    }

    if (firstTraversalId.has_value()) {
        selectTraversal(*firstTraversalId);
    }
}

void TraversalMenu::wireControls()
{
    colourSelector.onColourPicked = [this](juce::Colour pickedColour) {
        TraversalProperties traversal(currentTraversalData);

        traversal.colour.setValue(pickedColour.toString(), JuceKit::Edit::join(this->undoManager));
    };

    displayMenu.look                    = KitUI::ItemSelector::Look::Header;
    displayMenu.labelEditor.autoFitText = false;
    displayMenu.onItemSelected          = [this](int traversalId) { selectTraversal(traversalId); };

    displayMenu.button.setTooltip("Display Options");
}

void TraversalMenu::addSettingRows()
{
    const KitUI::NumberRange multiplierRange { .minimum = TraversalInfo::Settings::minimumEditableTempoMultiplier, .maximum = TraversalInfo::Settings::maximumTempoMultiplier,
                                               .decimalPlaces = KitUI::ValueFormat::editableDecimalPlaces };

    const KitUI::NumberRange transposeRange { .minimum = TraversalInfo::Settings::minimumTranspose, .maximum = TraversalInfo::Settings::maximumTranspose, .showsPositiveSign = true };

    const KitUI::NumberRange velocityRange { .minimum = TraversalInfo::Settings::minimumVelocityMultiplier, .maximum = TraversalInfo::Settings::maximumVelocityMultiplier,
                                             .decimalPlaces = KitUI::ValueFormat::editableDecimalPlaces };

    panel.addNumberRow("Multiplier", multiplierEditor, multiplierRange);
    panel.addNumberRow("Channel", channelEditor, FieldRanges::midiChannel);
    panel.addNumberRow("Transpose", transposeEditor, transposeRange);
    panel.addNumberRow("Velocity", velocityEditor, velocityRange);

    panel.addRow("Colour", colourSelector);
}