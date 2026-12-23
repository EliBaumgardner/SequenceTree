module SequenceTree.Editor;

NodePropertyEditors::NodePropertyEditors(juce::UndoManager& undo)
    : undoManager(undo)
{
    setInterceptsMouseClicks(false, true);

    for (auto& row : rows) {
        auto format = std::make_unique<KitUI::NumberFormat>(row.minimum, row.maximum);

        format->prefix            = row.prefix;
        format->suffix            = row.suffix;
        row.field.editor.backdrop = KitUI::ValueEditor::Backdrop::None;

        row.field.editor.setFormat(std::move(format));

        row.field.label.setText(row.labelText, juce::dontSendNotification);

        addChildComponent(row.field);
    }
}

void NodePropertyEditors::paint(juce::Graphics& graphics)
{
    auto& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const int spacing = juce::roundToInt(KitUI::Theme::barHeight * KitUI::Theme::menuSpacingRatio);

    graphics.setColour(lookAndFeel.borderColour);

    for (const auto& row : rows) {
        if (!row.field.isVisible()) {
            continue;
        }

        const auto fieldBounds = row.field.getBounds().toFloat();

        const float dividerY = fieldBounds.getY() - spacing * 0.5f;

        const auto divider = fieldBounds.withY(dividerY).withHeight(KitUI::Theme::borderThickness);

        graphics.fillRect(divider);
    }
}

void NodePropertyEditors::showNode(const Node& node)
{
    const bool hasNodeTree = node.nodeValueTree.isValid();
    const bool hasMidiNote = node.midiNoteData.isValid();
    const bool hasSubLoop  = hasNodeTree && ! node.arrowPointsToParent;
    const bool isRoot      = node.nodeType == NodeInfo::Kind::Root;

    for (auto& row : rows) {
        juce::ValueTree boundTree = node.nodeValueTree;

        juce::Identifier boundProperty = row.property;

        bool isShown = hasNodeTree;

        if (row.source == RowSource::SubLoop) {
            isShown = hasSubLoop;
        }

        if (row.source == RowSource::SubLoop && isRoot) {
            boundProperty = ValueTreeIdentifiers::LoopLimit;
        }

        if (row.source == RowSource::MidiNote) {
            boundTree = node.midiNoteData;
            isShown   = hasMidiNote;
        }

        if (isShown) {
            row.field.editor.bindEditor(boundTree, boundProperty);
        }

        row.field.setVisible(isShown);
    }
}

void NodePropertyEditors::layoutRows(const juce::Font& font, int labelWidth, int rowHeight, int spacing)
{
    auto bounds = getLocalBounds();

    for (auto& row : rows) {
        row.field.label.setFont(font);

        row.field.editor.setFontHeight(KitUI::Theme::textHeight);

        if (!row.field.isVisible()) {
            continue;
        }

        bounds.removeFromTop(spacing);

        row.field.labelWidth = labelWidth;

        row.field.setBounds(bounds.removeFromTop(rowHeight));
    }
}

int NodePropertyEditors::widestLabel(const juce::Font& font) const
{
    int width = 0;

    for (const auto& row : rows) {
        const int labelWidth = juce::GlyphArrangement::getStringWidthInt(font, row.labelText);

        width = juce::jmax(width, labelWidth);
    }

    return width;
}
