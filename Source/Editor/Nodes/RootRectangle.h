#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

/*
    The raised box on a root node where its traversals are typed: digits, spaces, commas and
    instance letters, up to 24 characters. RootNode owns it.
*/

class RootRectangle : public juce::Component
{
public:

    explicit RootRectangle(juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    ArsNovaUI::ValueEditor traversalEditor;
};
