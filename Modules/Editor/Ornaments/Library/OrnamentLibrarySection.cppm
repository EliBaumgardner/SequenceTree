module;

#include <functional>
#include <memory>
#include <vector>

export module SequenceTree.Editor:OrnamentLibrarySection;

import SequenceTree.Interface;
import SequenceTree.Processor;

import :OrnamentTile;

/*
    OrnamentLibrarySection displays one library in OrnamentSelectionPanel. Each OrnamentTile
    represents an ornament in the patch. Removing a library through
    OrnamentLibrarySection::confirmRemove leaves the published library on disk.
*/

class OrnamentLibrarySection : public juce::Component
{
public:

    OrnamentLibrarySection(OrnamentLibraries& ornamentLibraries, PublishedLibraries& publishedLibraries, juce::ValueTree library, juce::UndoManager& undoManager);

    void paint  (juce::Graphics& graphics) override;
    void resized() override;

    void syncTiles();

    void mouseDown(const juce::MouseEvent& event) override;

    int heightForWidth(int width) const;

    static constexpr int headerHeight = 26;
    static constexpr int headerInset  = 4;
    static constexpr int tileGap      = 8;
    static constexpr int addGlyphSide = 28;

    juce::ValueTree library;

    std::function<void()> onFoldChanged;

private:

    void configureLibraryControls();

    void toggleFold ();
    void addOrnament();

    void showMenu     ();
    void confirmRemove();

    enum class Fold { Open, Closed };

    OrnamentLibraries&  ornamentLibraries;
    PublishedLibraries& publishedLibraries;
    juce::UndoManager&  undoManager;

    ArsNovaUI::ValueEditor nameEditor;
    ArsNovaUI::IconButton  foldButton;
    ArsNovaUI::IconButton  addCard;
    juce::Component        body;

    Fold fold = Fold::Open;

    std::vector<std::unique_ptr<OrnamentTile>> tiles;
};
