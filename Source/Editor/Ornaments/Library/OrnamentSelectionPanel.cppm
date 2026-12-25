export module SequenceTree.Editor:OrnamentSelectionPanel;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;
import std;

import :OrnamentLibrarySection;
import :OrnamentToolBar;

/*
    OrnamentSelectionPanel lets the user browse the patch's ornament collections and import
    others. It checks for published libraries when the user opens the add menu, so a collection
    published by another plugin instance becomes available without reopening the window.
*/

class OrnamentSelectionPanel : public juce::Component,
                               private juce::ValueTree::Listener,
                               private juce::AsyncUpdater
{
public:

    OrnamentSelectionPanel(OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::UndoManager& undoManager);

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    juce::Point<int> narrowestSize();

    static constexpr int retractedWidth = KitUI::Theme::windowGutter * 2 + KitUI::PanelResizer::thickness + OrnamentToolBar::barWidth;

    KitUI::PanelResizer resizer;
    OrnamentToolBar     toolBar;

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

    JuceKit::TreeWatcher librariesWatcher { *this, ornamentLibraries.libraries };
};
