module SequenceTree.Editor;

import :MenuBar;

void MenuBar::configureIcons() {
    treeIcon.icon      = &KitUI::IconLibrary::get().fork;
    settingsIcon.icon  = &KitUI::IconLibrary::get().settings;
    nodeIcon.icon      = &KitUI::IconLibrary::get().ringDot;
    traversalIcon.icon = &KitUI::IconLibrary::get().route;
    terminalIcon.icon  = &KitUI::IconLibrary::get().terminal;

    treeIcon     .setTooltip("Tree");
    settingsIcon .setTooltip("Settings");
    nodeIcon     .setTooltip("Node settings");
    traversalIcon.setTooltip("Traversal settings");
    terminalIcon .setTooltip("Traversal rules");

    treeIcon.setEnabled(false);
}

MenuBar::MenuBar(NodeCanvas& nodeCanvas)
    : KitUI::Bar(nodeCanvas, Orientation::Vertical, iconInsetRatio)
{
    configureIcons();

    addChildComponent(treeIcon);

    addAndMakeVisible(settingsIcon);
    addAndMakeVisible(nodeIcon);
    addAndMakeVisible(traversalIcon);
    addAndMakeVisible(terminalIcon);
}

int MenuBar::narrowestHeight(int barWidth) const
{
    const int iconInset = juce::roundToInt(barWidth * iconInsetRatio);
    const int iconWidth = barWidth - iconInset * 2;

    const IconColumn column = columnFor(iconWidth);

    return column.height + iconInset * 2;
}

void MenuBar::paintOverBar(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    graphics.setColour(lookAndFeel.accentColour);

    for (const KitUI::IconButton* icon : { &nodeIcon, &traversalIcon, &terminalIcon }) {
        if (icon->state.isSelected) {
            const auto iconBounds = icon->getBounds().toFloat();

            const float markerInset  = iconBounds.getHeight() * markerInsetRatio;
            const float markerRadius = KitUI::Theme::selectedMarkerWidth * 0.5f;

            const auto marker = juce::Rectangle<float>(0.0f, iconBounds.getY(), KitUI::Theme::selectedMarkerWidth, iconBounds.getHeight())
                                    .reduced(0.0f, markerInset);

            graphics.fillRoundedRectangle(marker, markerRadius);
        }
    }
}

void MenuBar::resized()
{
    const auto bounds = getContentBounds();

    const int titlebarInset  = juce::roundToInt(MenuArea::stripHeight * KitUI::Theme::contentInsetRatio);
    const int titlebarButton = MenuArea::stripHeight - titlebarInset * 2;

    const IconColumn column = columnFor(bounds.getWidth());

    const auto iconSlot = bounds.withHeight(column.iconHeight);

    treeIcon    .setBounds(bounds.getX(), titlebarInset, bounds.getWidth(), titlebarButton);
    settingsIcon.setBounds(bounds.getX(), titlebarInset, bounds.getWidth(), titlebarButton);

    nodeIcon     .setBounds(iconSlot.translated(0, column.nodeY));
    traversalIcon.setBounds(iconSlot.translated(0, column.traversalY));
    terminalIcon .setBounds(iconSlot.translated(0, column.terminalY));
}

MenuBar::IconColumn MenuBar::columnFor(int iconWidth)
{
    const int iconGap  = juce::roundToInt(iconWidth * KitUI::Theme::iconGapRatio);
    const int groupGap = juce::roundToInt(iconWidth * groupGapRatio);

    IconColumn column;

    column.iconHeight = juce::roundToInt(iconWidth * KitUI::Theme::buttonAspectRatio);
    column.nodeY      = column.iconHeight + groupGap;
    column.traversalY = column.nodeY + column.iconHeight + iconGap;
    column.terminalY  = column.traversalY + column.iconHeight + iconGap;
    column.height     = column.terminalY + column.iconHeight;

    return column;
}
