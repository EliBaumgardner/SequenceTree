#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <ArsNovaUI/Editors/ValueEditor.h>

/*
    RootRectangle is the text field beside a RootNode. The user enters the traversal numbers and
    instance letters that identify which walks start at that root. RootNode interprets the list
    using TraversalFlagFormat.
*/

class RootRectangle : public juce::Component
{
public:

    explicit RootRectangle(juce::UndoManager& undoManager);

    void paint(juce::Graphics& graphics) override;
    void resized() override;

    ArsNovaUI::ValueEditor traversalEditor;
};
