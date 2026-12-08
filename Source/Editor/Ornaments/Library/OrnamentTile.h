#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Editors/ValueEditor.h>

/*
    The card for one ornament in a library: its symbol, its editable name, and a note when it is a
    draft or has unpublished changes. Clicking it makes it the active ornament, the one being edited
    and the one the ornament tool applies; right-clicking duplicates it or removes it from the
    patch, asking first, which leaves any copy published to its library on disk.

    OrnamentLibrarySection owns one for each ornament.
*/

class OrnamentLibraries;

class OrnamentTile : public juce::Component, public juce::SettableTooltipClient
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

    void confirmRemove();
    void confirmDelete();

    OrnamentLibraries& ornamentLibraries;
    juce::UndoManager& undoManager;

    ArsNovaUI::ValueEditor nameTag;
};
