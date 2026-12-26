module SequenceTree.Editor;

OrnamentSelectionPanel::OrnamentSelectionPanel(OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::UndoManager& undoManager)
    : resizer           (KitUI::PanelResizer::Edge::Left),
      toolBar           (undoManager),
      ornamentLibraries (ornamentLibraries),
      publishedLibraries(publishedLibraries),
      undoManager       (undoManager)
{
    toolBar.addButton->onClick = [this]() { showAddMenu(); };

    viewport.setViewedComponent(&sectionList, false);
    viewport.setScrollBarsShown(true, false);

    listFrame.addAndMakeVisible(viewport);
    addAndMakeVisible(listFrame);
    addAndMakeVisible(toolBar);
    addAndMakeVisible(resizer);

    triggerAsyncUpdate();
}

void OrnamentSelectionPanel::paint(juce::Graphics& graphics)
{
    KitUI::CustomLookAndFeel& lookAndFeel = KitUI::CustomLookAndFeel::get(*this);

    const float lineBottom = static_cast<float>(getHeight());

    graphics.setColour(lookAndFeel.windowColour);
    graphics.fillRect(getLocalBounds());

    graphics.setColour(lookAndFeel.borderColour);
    graphics.drawVerticalLine(0, 0.0f, lineBottom);

    if (listFrame.getWidth() > 0) {
        lookAndFeel.drawPane(graphics, listFrame.getBounds().toFloat());
    }
}

void OrnamentSelectionPanel::resized()
{
    auto bounds = getLocalBounds();

    bounds.removeFromLeft(KitUI::Theme::windowGutter);

    resizer.setBounds(bounds.removeFromLeft(KitUI::PanelResizer::thickness));
    toolBar.setBounds(bounds.removeFromLeft(OrnamentToolBar::barWidth));

    bounds.removeFromRight(KitUI::Theme::windowGutter);

    listFrame.setBounds(bounds.withTrimmedLeft(KitUI::Theme::windowGutter).reduced(0, KitUI::Theme::windowGutter));

    const int viewportWidth = juce::jmax(listFrame.getWidth(), listMinimumWidth());
    const int viewportX     = listFrame.getWidth() - viewportWidth;

    viewport.setBounds(viewportX, 0, viewportWidth, listFrame.getHeight());

    layoutSections();
}

juce::Point<int> OrnamentSelectionPanel::narrowestSize()
{
    const int sectionHeight   = OrnamentLibrarySection::headerHeight + OrnamentLibrarySection::tileGap * 2 + OrnamentTile::tileHeight;
    const int listHeight      = KitUI::Theme::windowGutter * 2 + sectionHeight;
    const int narrowestWidth  = retractedWidth + KitUI::Theme::windowGutter + listMinimumWidth();
    const int narrowestHeight = juce::jmax(toolBar.narrowestHeight(), listHeight);

    return { narrowestWidth, narrowestHeight };
}

void OrnamentSelectionPanel::showAddMenu()
{
    KitUI::ContextMenu menu;

    publishedLibraries.rescan();

    for (const juce::ValueTree& library : publishedLibraries.libraries) {
        const LibraryProperties libraryInfo(library);

        const juce::String libraryName = libraryInfo.libraryName;

        KitUI::ContextMenu libraryMenu;

        libraryMenu.addItem("whole library", KitUI::ContextMenu::ItemKind::Action, [this, library]() {
            const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

            ornamentLibraries.addPublished(library, {}, edit);
        });

        libraryMenu.addSeparator();

        for (const juce::ValueTree& ornament : library) {
            const OrnamentProperties ornamentInfo(ornament);

            const juce::String ornamentUid  = ornamentInfo.ornamentUid;
            const juce::String ornamentName = ornamentInfo.ornamentName;

            libraryMenu.addItem(ornamentName, KitUI::ContextMenu::ItemKind::Action, [this, library, ornament, ornamentUid]() {
                const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

                ornamentLibraries.addPublished(library, ornament, edit);

                ornamentLibraries.activeOrnamentUid.setValue(ornamentUid, JuceKit::Edit::untracked);
            });
        }

        menu.addSubMenu(libraryName, std::move(libraryMenu));
    }

    if (publishedLibraries.libraries.getNumChildren() == 0) {
        menu.addItem("no saved libraries", KitUI::ContextMenu::ItemKind::Action, nullptr, false);
    }

    menu.addSeparator();

    menu.addItem("new library", KitUI::ContextMenu::ItemKind::Action, [this]() {
        const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

        ornamentLibraries.addLibrary("New Library", edit);
    });

    menu.addItem("import from file...", KitUI::ContextMenu::ItemKind::Action, [this]() { chooseLibraryFile(); });

    menu.show(*toolBar.addButton);
}

void OrnamentSelectionPanel::chooseLibraryFile()
{
    const int chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories;

    fileChooser = std::make_unique<juce::FileChooser>("Add a library", juce::File::getSpecialLocation(juce::File::userHomeDirectory), "*.ornaments");

    fileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser) {
        const juce::File file = chooser.getResult();

        const juce::String refusal = file.getFileName() + " is already a saved library, is not an ornament library, or could not be written to the library folder.";

        if (file == juce::File()) {
            return;
        }

        const juce::ValueTree imported = publishedLibraries.importLibrary(file);

        if (imported.isValid()) {
            const JuceKit::Edit edit = JuceKit::Edit::begin(undoManager);

            ornamentLibraries.addPublished(imported, {}, edit);

            return;
        }

        KitUI::Dialog::showNotice(*this, "Library not added", refusal);
    });
}

void OrnamentSelectionPanel::layoutSections()
{
    const int width = viewport.getMaximumVisibleWidth();
    int       top   = 0;

    for (const std::unique_ptr<OrnamentLibrarySection>& section : sections) {
        const int height = section->heightForWidth(width);

        section->setBounds(0, top, width, height);

        top += height;
    }

    sectionList.setSize(width, top);
}

void OrnamentSelectionPanel::handleAsyncUpdate()
{
    std::vector<std::unique_ptr<OrnamentLibrarySection>> synced;

    for (const juce::ValueTree& library : ornamentLibraries.libraries) {
        const auto match = std::find_if(sections.begin(), sections.end(), [&library](const std::unique_ptr<OrnamentLibrarySection>& section) {
            return section != nullptr && section->library == library;
        });

        if (match != sections.end()) {
            synced.push_back(std::move(*match));

            synced.back()->syncTiles();

            continue;
        }

        synced.push_back(std::make_unique<OrnamentLibrarySection>(ornamentLibraries, publishedLibraries, library, undoManager));

        synced.back()->onFoldChanged = [this]() { layoutSections(); };

        sectionList.addAndMakeVisible(*synced.back());
    }

    sections = std::move(synced);

    layoutSections();
}

void OrnamentSelectionPanel::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child)
{
    if (child.getType() == ValueTreeIdentifiers::OrnamentLibrary || child.getType() == ValueTreeIdentifiers::OrnamentData) {
        triggerAsyncUpdate();

        return;
    }

    repaint();
}

void OrnamentSelectionPanel::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int index)
{
    if (child.getType() == ValueTreeIdentifiers::OrnamentLibrary || child.getType() == ValueTreeIdentifiers::OrnamentData) {
        triggerAsyncUpdate();

        return;
    }

    repaint();
}

void OrnamentSelectionPanel::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)
{
    if (property != ValueTreeIdentifiers::OrnamentName && property != ValueTreeIdentifiers::LibraryName) {
        repaint();
    }
}

int OrnamentSelectionPanel::listMinimumWidth() const
{
    const int tileArea = OrnamentLibrarySection::tileGap * 2 + OrnamentTile::tileWidth;

    return viewport.getScrollBarThickness() + tileArea;
}

