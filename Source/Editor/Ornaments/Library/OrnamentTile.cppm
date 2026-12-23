export module SequenceTree.Editor:OrnamentTile;

import "Libraries/JuceInterface.h";
import SequenceTree.Processor;
import std;

/*
    OrnamentTile represents one ornament in an OrnamentLibrarySection. Clicking the tile selects
    the ornament for both OrnamentBuildPanel and the graph's ornament tool. The tile shows whether
    the ornament has unpublished changes. Removing the ornament from the patch leaves any
    published copy on disk.

    Reading the symbol and comparing the ornament with its published copy take longer than drawing
    the tile. OrnamentTile keeps both results in appearance until the ornament changes.
*/

class OrnamentTile : public juce::Component, public juce::SettableTooltipClient, private juce::ValueTree::Listener
{
public:

    OrnamentTile(OrnamentLibraries& ornamentLibraries, juce::ValueTree ornament, juce::UndoManager& undoManager);
    ~OrnamentTile() override;

    void paint(juce::Graphics& graphics) override;

    void mouseDown(const juce::MouseEvent& event) override;

    static constexpr int tileWidth     = 72;
    static constexpr int tileHeight    = 84;
    static constexpr int nameTagHeight = 18;
    static constexpr int nameTagInset  = 4;
    static constexpr int markerHeight  = 14;

    juce::ValueTree ornament;

private:

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property)            override;
    void valueTreeChildAdded     (juce::ValueTree& parent, juce::ValueTree& child)                    override;
    void valueTreeChildRemoved   (juce::ValueTree& parent, juce::ValueTree& child, int previousIndex) override;

    void readAppearance  ();
    void forgetAppearance();
    void confirmRemove   ();
    void confirmDelete   ();

    struct Appearance
    {
        juce::String status;

        std::vector<KitUI::SymbolStroke> symbolStrokes;
    };

    OrnamentLibraries& ornamentLibraries;
    juce::UndoManager& undoManager;

    KitUI::ValueEditor nameTag;

    std::optional<Appearance> appearance;
};
