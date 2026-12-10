#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <ArsNovaUI/Canvas/DynamicPort.h>

/*
    The editor's keyboard commands: which window-wide shortcuts exist, their default keys, and what
    each one does. Space plays and pauses in the standalone app; Q turns the note preview tool on and
    off; delete, undo, redo, copy, paste and select all act on the graph, and a paste lands under the mouse when it is over the canvas and in
    the middle of the view otherwise.

    It also decides where a key press goes. A command goes to the focused window or component when
    that one handles it, and here otherwise, so the ornament window's own undo and redo work while it
    has focus and every other shortcut still reaches the graph.

    PluginEditor owns it, builds it after the bars and the canvas it acts on, and attaches its key
    mappings to the window the editor sits in.
*/

class SequenceTreeAudioProcessor;
class Titlebar;
class NodeCanvas;
class SelectionGestures;

class EditorCommandManager : public juce::ApplicationCommandManager,
                             public juce::ApplicationCommandTarget
{
public:

    EditorCommandManager(SequenceTreeAudioProcessor& processor, Titlebar& titleBar, NodeCanvas& nodeCanvas, ArsNovaUI::DynamicPort& port, SelectionGestures& selectionGestures);

    void getAllCommands(juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& info) override;

    bool perform(const InvocationInfo& info) override;

    ApplicationCommandTarget* getFirstCommandTarget(juce::CommandID commandID) override;
    ApplicationCommandTarget* getNextCommandTarget () override;

private:
    juce::Point<int> pastePositionOnCanvas();

    SequenceTreeAudioProcessor& processor;
    Titlebar&                   titleBar;
    NodeCanvas&                 nodeCanvas;
    ArsNovaUI::DynamicPort&     port;
    SelectionGestures&          selectionGestures;

    static constexpr juce::CommandID togglePlaybackCommand    = 1;
    static constexpr juce::CommandID toggleNotePreviewCommand = 2;
};
