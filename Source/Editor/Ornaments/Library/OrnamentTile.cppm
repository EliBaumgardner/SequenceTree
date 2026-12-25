export module SequenceTree.Editor:OrnamentTile;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;
import std;

/*
    OrnamentTile lets the user select an ornament in the library and see its publication status. A
    draft has never been published. Once published, changes to the name or symbol count as
    unpublished changes even if the phrase sounds the same.
*/

class OrnamentTile : public juce::Component, public juce::SettableTooltipClient, private juce::ValueTree::Listener
{
public:

    OrnamentTile(OrnamentLibraries& ornamentLibraries, juce::ValueTree ornament, juce::UndoManager& undoManager);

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

        std::vector<JuceKit::SymbolStroke> symbolStrokes;
    };

    OrnamentLibraries& ornamentLibraries;
    juce::UndoManager& undoManager;

    KitUI::ValueEditor nameTag;

    std::optional<Appearance> appearance;

    JuceKit::TreeWatcher ornamentWatcher { *this, ornament };
};
