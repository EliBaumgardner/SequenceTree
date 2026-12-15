#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "OrnamentLibrarySection.h"
#include "Editor/Ornaments/Bar/OrnamentToolBar.h"
#include <ArsNovaUI/PanelResizer.h>

#include <memory>
#include <vector>

/*
    The scrolling list of the patch's ornament libraries in the ornament window, with a bar down its
    inner side that holds the buttons of the whole ornament window: the button adding to the patch
    (a whole library saved on disk or one of its ornaments, a new empty library, or a library
    imported from a file) and the build tools wired by OrnamentBuildPanel. The libraries on disk are
    read again each time the add menu opens. A handle on the bar's outer edge, set in from the
    panel's edge by the window gutter as the main window's handle is, resizes the panel and can
    drag it shut until only the handle and the bar show, with the window gutter still left beside
    the window's edge; the list's frame, rounded corners and all, narrows with the panel and ends
    at the bar, while the list inside keeps its narrowest width and is covered from the side of
    the bar like a curtain, rather than squeezed. It follows the patch's ornaments and rebuilds
    its sections when a library or ornament is added or removed, keeping those still there.

    OrnamentWindow owns it.
*/

class OrnamentLibraries;
class PublishedLibraries;

class OrnamentSelectionPanel : public juce::Component,
                               private juce::ValueTree::Listener,
                               private juce::AsyncUpdater
{
public:

    OrnamentSelectionPanel(OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::UndoManager& undoManager);
    ~OrnamentSelectionPanel() override;

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    int retractedWidth() const;

    juce::Point<int> narrowestSize() const;

    static constexpr float resizerWidthRatio = 0.167f;

    ArsNovaUI::PanelResizer resizer;
    OrnamentToolBar         toolBar;

private:

    void showAddMenu      ();
    void chooseLibraryFile();
    void layoutSections   ();

    void handleAsyncUpdate() override;

    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int index) override;
    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    int listMinimumWidth() const;

    OrnamentLibraries&  ornamentLibraries;
    PublishedLibraries& publishedLibraries;
    juce::UndoManager&  undoManager;

    juce::Viewport viewport;

    juce::Component listFrame;
    juce::Component sectionList;

    std::vector<std::unique_ptr<OrnamentLibrarySection>> sections;

    std::unique_ptr<juce::FileChooser> fileChooser;
};
