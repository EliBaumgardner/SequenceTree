module SequenceTree.Editor;

NodeMenu::NodeMenu(KitUI::NodeManager& nodeManager, GraphState& graphState, juce::ValueTree colourPresets, juce::UndoManager& undoManager)
    : graphState    (graphState),
      undoManager   (undoManager),
      nodeManager   (nodeManager),
      colourSelector(colourPresets, undoManager)
{
    colourSelector.onColourPicked = [this](juce::Colour pickedColour) {
        if (! selectedNodeId.has_value()) {
            return;
        }

        this->graphState.setNodeColour(*selectedNodeId, pickedColour.toString(), JuceKit::Edit::join(this->undoManager));
    };

    addChildComponent(panel);

    panel.captionDivisor = captionDivisor;

    panel.addRow("COL", colourSelector);

    for (NumberRow& row : numberRows) {
        panel.addNumberRow(row.caption, row.editor, row.range);
    }

    nodeManager.nodeSelectedListeners.add(this);
}

NodeMenu::~NodeMenu()
{
    nodeManager.nodeSelectedListeners.remove(this);
}

void NodeMenu::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    if (selectedNodeId.has_value()) {
        lookAndFeel.drawPane(graphics, getLocalBounds().toFloat());

        return;
    }

    const auto font = lookAndFeel.font(KitUI::Theme::FontStyle::Regular, KitUI::Theme::textHeight);

    graphics.setColour(lookAndFeel.mutedTextColour);
    graphics.setFont(font);

    graphics.drawFittedText("Left click a node to edit it", getLocalBounds().reduced(KitUI::PropertyPanel::rowInset), juce::Justification::centred, 2);
}

void NodeMenu::resized()
{
    const juce::Rectangle<int> area = getLocalBounds().reduced(KitUI::PropertyPanel::rowInset);

    const int contentWidth = panel.contentWidthFor(area.getWidth());

    panel.setBounds(area.withWidth(contentWidth));
}

int NodeMenu::narrowestHeight() const
{
    return KitUI::PropertyPanel::rowInset * 2 + panel.fullHeight();
}

void NodeMenu::nodeSelectionChanged(KitUI::CanvasNode* canvasNode, bool selected)
{
    const auto* node = static_cast<const Node*>(canvasNode);

    const bool hasSelection = selected && node != nullptr;

    if (hasSelection) {
        const juce::Colour defaultColour = KitUI::CustomLookAndFeel::get(*this).defaultNodeColour;

        selectedNodeId = node->nodeId;

        colourSelector.bindColour(node->nodeValueTree, ValueTreeIdentifiers::NodeColour, defaultColour);

        showNode(*node);
    }
    else {
        selectedNodeId.reset();
    }

    panel.setVisible(hasSelection);

    repaint();
}

void NodeMenu::showNode(const Node& node)
{
    const bool hasNodeTree = node.nodeValueTree.isValid();
    const bool hasMidiNote = node.midiNoteData.isValid();
    const bool hasSubLoop  = hasNodeTree && ! node.arrowPointsToParent;
    const bool isRoot      = node.nodeType == NodeInfo::Kind::Root;

    for (NumberRow& row : numberRows) {
        juce::ValueTree boundTree = node.nodeValueTree;

        juce::Identifier boundProperty = row.property;

        bool isShown = false;

        switch (row.source) {
            case RowSource::NodeTree: {
                isShown = hasNodeTree;

                break;
            }
            case RowSource::SubLoop: {
                isShown = hasSubLoop;

                if (isRoot) {
                    boundProperty = ValueTreeIdentifiers::LoopLimit;
                }

                break;
            }
            case RowSource::MidiNote: {
                boundTree = node.midiNoteData;
                isShown   = hasMidiNote;

                break;
            }
        }

        if (isShown) {
            row.editor.bindEditor(boundTree, boundProperty);
        }

        panel.showRow(row.editor, isShown);
    }
}
