module;

#include <memory>
#include <vector>

export module SequenceTree.Editor:OrnamentSelectionPanel;

import SequenceTree.Interface;
import SequenceTree.Processor;

import :OrnamentLibrarySection;
import :OrnamentToolBar;

/*
    OrnamentSelectionPanel displays the patch's libraries in OrnamentWindow. Each
    OrnamentLibrarySection contains the tiles used to select an ornament to edit or attach to a
    node.

    OrnamentSelectionPanel::showAddMenu reads the published libraries from disk so the user can
    add a whole library or an individual ornament. Collapsing the list keeps OrnamentToolBar
    available.
*/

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
