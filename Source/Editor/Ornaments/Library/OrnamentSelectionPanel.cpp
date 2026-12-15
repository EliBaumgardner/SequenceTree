#include "OrnamentSelectionPanel.h"
#include <ArsNovaUI/Menus/Dialog.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/Menus/ContextMenu.h>
#include "Processor/Document/Ornaments/OrnamentLibraries.h"
#include "Processor/Document/Ornaments/PublishedLibraries.h"
#include "Processor/Document/Schema/TypedProperties.h"

#include <algorithm>

OrnamentSelectionPanel::OrnamentSelectionPanel(OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::UndoManager& undoManager)
    : resizer           (ArsNovaUI::PanelResizer::Edge::Left),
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

    ornamentLibraries.libraries.addListener(this);

    triggerAsyncUpdate();
}

OrnamentSelectionPanel::~OrnamentSelectionPanel()
{
    ornamentLibraries.libraries.removeListener(this);
}

void OrnamentSelectionPanel::paint(juce::Graphics& graphics)
{
    ArsNovaUI::CustomLookAndFeel& lookAndFeel = ArsNovaUI::CustomLookAndFeel::get(*this);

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

    const int resizerWidth = juce::roundToInt(ArsNovaUI::Theme::barHeight * resizerWidthRatio);

    bounds.removeFromLeft(ArsNovaUI::Theme::windowGutter);

    resizer.setBounds(bounds.removeFromLeft(resizerWidth));
    toolBar.setBounds(bounds.removeFromLeft(OrnamentToolBar::barWidth));

    bounds.removeFromRight(ArsNovaUI::Theme::windowGutter);

    listFrame.setBounds(bounds.withTrimmedLeft(ArsNovaUI::Theme::windowGutter).reduced(0, ArsNovaUI::Theme::windowGutter));

    const int viewportWidth = juce::jmax(listFrame.getWidth(), listMinimumWidth());
    const int viewportX     = listFrame.getWidth() - viewportWidth;

    viewport.setBounds(viewportX, 0, viewportWidth, listFrame.getHeight());

    layoutSections();
}

int OrnamentSelectionPanel::retractedWidth() const
{
    const int resizerWidth = juce::roundToInt(ArsNovaUI::Theme::barHeight * resizerWidthRatio);

    return ArsNovaUI::Theme::windowGutter * 2 + resizerWidth + OrnamentToolBar::barWidth;
}

juce::Point<int> OrnamentSelectionPanel::narrowestSize() const
{
    const int sectionHeight   = OrnamentLibrarySection::headerHeight + OrnamentLibrarySection::tileGap * 2 + OrnamentTile::tileHeight;
    const int listHeight      = ArsNovaUI::Theme::windowGutter * 2 + sectionHeight;
    const int narrowestWidth  = retractedWidth() + ArsNovaUI::Theme::windowGutter + listMinimumWidth();
    const int narrowestHeight = juce::jmax(toolBar.narrowestHeight(), listHeight);

    return { narrowestWidth, narrowestHeight };
}

void OrnamentSelectionPanel::showAddMenu()
{
    ArsNovaUI::ContextMenu menu;

    publishedLibraries.rescan();

    for (const juce::ValueTree& library : publishedLibraries.libraries) {
        const LibraryProperties libraryInfo(library);

        const juce::String libraryName = libraryInfo.libraryName;

        ArsNovaUI::ContextMenu libraryMenu;

        libraryMenu.addItem("whole library", ArsNovaUI::ContextMenu::ItemKind::Action, [this, library]() {
            undoManager.beginNewTransaction();

            ornamentLibraries.addPublished(library, {}, &undoManager);
        });

        libraryMenu.addSeparator();

        for (const juce::ValueTree& ornament : library) {
            const OrnamentProperties ornamentInfo(ornament);

            const juce::String ornamentUid  = ornamentInfo.ornamentUid;
            const juce::String ornamentName = ornamentInfo.ornamentName;

            libraryMenu.addItem(ornamentName, ArsNovaUI::ContextMenu::ItemKind::Action, [this, library, ornament, ornamentUid]() {
                undoManager.beginNewTransaction();

                ornamentLibraries.addPublished(library, ornament, &undoManager);

                ornamentLibraries.activeOrnamentUid.setValue(ornamentUid, nullptr);
            });
        }

        menu.addSubMenu(libraryName, std::move(libraryMenu));
    }

    if (publishedLibraries.libraries.getNumChildren() == 0) {
        menu.addItem("no saved libraries", ArsNovaUI::ContextMenu::ItemKind::Action, nullptr, false);
    }

    menu.addSeparator();

    menu.addItem("new library", ArsNovaUI::ContextMenu::ItemKind::Action, [this]() {
        undoManager.beginNewTransaction();

        ornamentLibraries.addLibrary("New Library", &undoManager);
    });

    menu.addItem("import from file...", ArsNovaUI::ContextMenu::ItemKind::Action, [this]() { chooseLibraryFile(); });

    menu.show(*toolBar.addButton);
}

void OrnamentSelectionPanel::chooseLibraryFile()
{
    const int chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectDirectories;

    fileChooser = std::make_unique<juce::FileChooser>("Add a library", juce::File::getSpecialLocation(juce::File::userHomeDirectory), "*.ornaments");

    fileChooser->launchAsync(chooserFlags, [this](const juce::FileChooser& chooser) {
        const juce::File file = chooser.getResult();

        ArsNovaUI::Dialog dialog;

        if (file == juce::File()) {
            return;
        }

        const juce::ValueTree imported = publishedLibraries.importLibrary(file);

        if (imported.isValid()) {
            undoManager.beginNewTransaction();

            ornamentLibraries.addPublished(imported, {}, &undoManager);

            return;
        }

        dialog.title   = "Library not added";
        dialog.message = file.getFileName() + " is already a saved library, or is not an ornament library.";
        dialog.addButton("OK", nullptr);
        dialog.show(*this);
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

