#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/*
    The editor's keyboard command dispatcher. A command such as undo goes to the focused window or
    component when that one handles the command, and to the editor otherwise, so the ornament
    window's own undo and redo work while it has focus and every other shortcut still reaches the
    editor.

    PluginEditor owns it.
*/

class EditorCommandManager : public juce::ApplicationCommandManager
{
public:

    explicit EditorCommandManager(juce::ApplicationCommandTarget& windowTarget);

    juce::ApplicationCommandTarget* getFirstCommandTarget(juce::CommandID commandID) override;

private:

    juce::ApplicationCommandTarget& windowTarget;
};
