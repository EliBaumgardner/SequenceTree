export module SequenceTree.Editor:OrnamentPane;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Processor;
import std;

/*
    OrnamentPane shows the symbol of the phrase selected in the ornament library. Its button lets
    the user open the library or turn on the tool that applies the phrase to notes. Selecting a
    phrase alone leaves the graph unchanged.
*/

class OrnamentPane : public KitUI::ButtonPane, private juce::ValueTree::Listener
{
public:

    explicit OrnamentPane(OrnamentLibraries& ornamentLibraries);

    std::function<void()> onToolRequested;
    std::function<void()> onWindowRequested;

    KitUI::IconButton* button = nullptr;

private:

    void paintGlyph(juce::Graphics& graphics, juce::Rectangle<float> bounds, const KitUI::ButtonState& state);
    void showActiveOrnamentName ();

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

    static constexpr float gridCellsPerHeight = 5.0f;

    OrnamentLibraries& ornamentLibraries;

    JuceKit::TreeWatcher librariesWatcher { *this, ornamentLibraries.libraries };
};
