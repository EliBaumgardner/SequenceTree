module SequenceTree.Editor;

import :MenuBar;

MenuBar::MenuBar(NodeCanvas& nodeCanvas)
    : KitUI::Bar(nodeCanvas, Orientation::Vertical, iconInsetRatio)
{
    configureIcons();

    addChildComponent(treeIcon);

    addAndMakeVisible(settingsIcon);
    addAndMakeVisible(nodeIcon);
    addAndMakeVisible(traversalIcon);
    addAndMakeVisible(terminalIcon);

    setSize(MenuArea::menuBarWidth, MenuArea::menuBarWidth);
}

void MenuBar::resized()
{
    const juce::Rectangle<int> content = getContentBounds();

    const int titlebarInset  = juce::roundToInt(MenuArea::stripHeight * KitUI::Theme::contentInsetRatio);
    const int titlebarButton = MenuArea::stripHeight - titlebarInset * 2;

    const juce::Rectangle<int> titlebarSlot = content.withY(titlebarInset).withHeight(titlebarButton);

    const KitUI::Bar::Layout layout = makeLayout();

    treeIcon    .setBounds(titlebarSlot);
    settingsIcon.setBounds(titlebarSlot);

    placeLayout(layout);
}

int MenuBar::narrowestHeight()
{
    const KitUI::Bar::Layout layout = makeLayout();

    return layoutLength(layout);
}

void MenuBar::configureIcons()
{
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

    markedIcons = { &nodeIcon, &traversalIcon, &terminalIcon };
}

KitUI::Bar::Layout MenuBar::makeLayout()
{
    const int iconWidth  = getContentBounds().getWidth();
    const int iconHeight = juce::roundToInt(iconWidth * KitUI::Theme::buttonAspectRatio);
    const int iconGap    = juce::roundToInt(iconWidth * KitUI::Theme::iconGapRatio);
    const int groupGap   = juce::roundToInt(iconWidth * groupGapRatio);

    const KitUI::Bar::Group panelIcons { { &nodeIcon, iconHeight }, { &traversalIcon, iconHeight }, { &terminalIcon, iconHeight } };

    KitUI::Bar::Layout layout;

    layout.start        = { panelIcons };
    layout.startPadding = iconHeight + groupGap;
    layout.endPadding   = 0;
    layout.itemGap      = iconGap;

    return layout;
}
