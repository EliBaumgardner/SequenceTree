export module SequenceTree.Editor:OrnamentLibrarySection;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;
import std;

import :OrnamentTile;

/*
    OrnamentLibrarySection displays one collection of ornaments in the patch. Users can add
    phrases to the collection or remove the collection from this patch. Removing it leaves the
    published library on disk available to other patches.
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

    KitUI::ValueEditor nameEditor;
    KitUI::IconButton  foldButton;
    KitUI::IconButton  addCard;
    juce::Component    body;

    Fold fold = Fold::Open;

    std::vector<std::unique_ptr<OrnamentTile>> tiles;
};
