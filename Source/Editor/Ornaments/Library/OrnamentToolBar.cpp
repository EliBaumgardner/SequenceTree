module SequenceTree.Editor;

OrnamentToolBar::OrnamentToolBar(juce::UndoManager& undoManager)
    : KitUI::Bar  (Orientation::Vertical, insetRatio),
      undoRedoPane(undoManager)
{
    setSize(barWidth, barWidth);

    configurePanes();

    addAndMakeVisible(libraryPane);
    addAndMakeVisible(undoRedoPane);

    addChildComponent(nodePane);
    addChildComponent(symbolPane);
    addChildComponent(publishPane);
}

void OrnamentToolBar::resized()
{
    const PaneStack topPanes    = shownPanes({ &libraryPane, &undoRedoPane });
    const PaneStack bottomPanes = shownPanes({ &nodePane, &symbolPane, &publishPane });

    const KitUI::Bar::Layout layout = makeLayout(topPanes, bottomPanes);

    placeLayout(layout);
}

int OrnamentToolBar::narrowestHeight()
{
    const KitUI::Bar::Layout layout = makeLayout({ &libraryPane, &undoRedoPane }, { &nodePane, &symbolPane, &publishPane });

    return layoutLength(layout);
}

void OrnamentToolBar::configurePanes()
{
    const int paneWidth    = getContentBounds().getWidth();
    const int buttonHeight = juce::roundToInt(paneWidth * KitUI::Theme::buttonAspectRatio);

    const KitUI::ButtonPane::Grid singleColumn { .cellWidth = paneWidth, .cellHeight = buttonHeight, .gap = KitUI::Theme::buttonGap, .edgeInset = 0 };

    nodePane.selection     = KitUI::ButtonPane::Selection::ExclusiveOrNone;
    addButton              = &libraryPane.addButton(KitUI::IconLibrary::get().add, "Add a library or ornament");
    hostButton             = &nodePane.addButton(KitUI::IconLibrary::get().hostNode, "Host node");
    nodeButton             = &nodePane.addButton(KitUI::IconLibrary::get().circle, "Node (deselect for arrows)");
    symbolButton           = &symbolPane.addButton(KitUI::IconLibrary::get().pencil, "Draw symbol");
    publishButton          = &publishPane.addButton(KitUI::IconLibrary::get().upload, "Publish");
    hostButton->state.look = KitUI::ButtonState::Look::Raised;
    nodeButton->state.look = KitUI::ButtonState::Look::Raised;

    for (KitUI::ButtonPane* pane : PaneStack { &libraryPane, &undoRedoPane, &nodePane, &symbolPane, &publishPane }) {
        pane->look       = KitUI::ButtonPane::Look::Flat;
        pane->gridLayout = singleColumn;
    }
}

KitUI::Bar::Layout OrnamentToolBar::makeLayout(const PaneStack& topPanes, const PaneStack& bottomPanes) const
{
    const int buttonHeight = juce::roundToInt(getContentBounds().getWidth() * KitUI::Theme::buttonAspectRatio);

    KitUI::Bar::Layout layout;

    layout.start        = groupsFor(topPanes, buttonHeight);
    layout.end          = groupsFor(bottomPanes, buttonHeight);
    layout.startPadding = 0;
    layout.endPadding   = 0;
    layout.sideGap      = unrelatedItemSpace;

    return layout;
}

OrnamentToolBar::PaneStack OrnamentToolBar::shownPanes(const PaneStack& panes)
{
    PaneStack shown;

    for (KitUI::ButtonPane* pane : panes) {
        if (pane->isVisible()) {
            shown.push_back(pane);
        }
    }

    return shown;
}

std::vector<KitUI::Bar::Group> OrnamentToolBar::groupsFor(const PaneStack& panes, int buttonHeight)
{
    std::vector<KitUI::Bar::Group> groups;

    for (KitUI::ButtonPane* pane : panes) {
        const int buttonCount = pane->getNumChildComponents();
        const int gapLength   = (buttonCount - 1) * KitUI::Theme::buttonGap;
        const int paneLength  = buttonCount * buttonHeight + gapLength;

        const KitUI::Bar::Group paneGroup { { pane, paneLength } };

        groups.push_back(paneGroup);
    }

    return groups;
}
