#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Processor/PluginProcessor.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Editor/Canvas/CanvasFrame.h"
#include "Editor/Canvas/NodeLimitWarning.h"
#include "Editor/Canvas/DroppedNotesWarning.h"
#include "Editor/Nodes/Node.h"
#include "Processor/AudioModel/RTGraphBuilder.h"
#include <ArsNovaUI/Canvas/DynamicPort.h>
#include "Editor/Bars/Titlebar.h"
#include "Editor/Bars/BottomBar.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include "Processor/Document/Graph/GraphState.h"
#include "Editor/Canvas/GraphDocument.h"
#include "Editor/Menus/MenuArea.h"
#include "Editor/Menus/TraversalMenu.h"
#include "Editor/Menus/NodeMenu.h"
#include "Editor/Canvas/NotePreviewGestures.h"
#include "Editor/Rules/TraversalRulesWindow.h"
#include "Editor/Ornaments/OrnamentWindow.h"
#include "EditorCommandManager.h"
#include <ArsNovaUI/Menus/SettingsMenu.h>
#include <ArsNovaUI/PopupWindow.h>
#include <ArsNovaUI/ScaledView.h>

/*
    The plugin's window, which exists only while it is open. It builds every part of the interface -
    the canvas and its mouse routing, the bars, the side menus and the frame - gives each the parts
    of the processor it uses, and owns the rules, settings and ornament windows. Once per display
    frame it shows playback on the canvas and follows play and stop. It handles the window-wide
    keys: space for play, and delete, undo, redo, copy, paste and select all on the graph, while the
    ornament window keeps its own undo and redo.

    It holds only views and input: the processor owns everything the sound needs, so closing the
    window does not affect playback.
*/

class SequenceTreeAudioProcessor;

class SequenceTreeAudioProcessorEditor  : public juce::AudioProcessorEditor,
                                          public juce::ApplicationCommandTarget
{

public:

    SequenceTreeAudioProcessorEditor (SequenceTreeAudioProcessor&);
    ~SequenceTreeAudioProcessorEditor() override;

    void paint  (juce::Graphics&) override;
    void resized() override;

    void parentHierarchyChanged() override;

    void getAllCommands(juce::Array<juce::CommandID>& commands) override;
    void getCommandInfo(juce::CommandID commandID, juce::ApplicationCommandInfo& info) override;

    bool perform(const InvocationInfo& info) override;

    juce::ApplicationCommandTarget* getNextCommandTarget() override;

    std::unique_ptr<NodeCanvas> nodeCanvas = nullptr;
    std::unique_ptr<Titlebar>   titleBar   = nullptr;

private:

    void configureWindowSize();
    void updateResizeLimits ();

    void wireCallbacks      ();

    std::unique_ptr<ArsNovaUI::SettingsMenu> makeSettingsMenu();

    juce::Component::SafePointer<juce::Component> keyListenerTarget;

    SequenceTreeAudioProcessor& audioProcessor;

    ArsNovaUI::CustomLookAndFeel lookAndFeel;

    EditorCommandManager commandManager { *this };

    std::unique_ptr<juce::PropertiesFile> interfaceSettings;

    juce::Component workspace;

    std::unique_ptr<ArsNovaUI::ScaledView> scaledView;

    GraphDocument       graphDocument;
    NotePreviewGestures notePreviewGestures;
    NodeLimitWarning    nodeLimitWarning;
    DroppedNotesWarning droppedNotesWarning;

    ArsNovaUI::PopupWindowLauncher traversalRulesLauncher {
        "Traversal Rules",
        [this]() {
            auto content = std::make_unique<TraversalRulesWindow>(lookAndFeel, audioProcessor.document.traversalRuleState, audioProcessor.document.undoManager);

            content->setSize(TraversalRulesWindow::defaultWidth, TraversalRulesWindow::defaultHeight);

            return content;
        }
    };

    ArsNovaUI::PopupWindowLauncher settingsLauncher {
        "Settings",
        [this]() {
            auto content = makeSettingsMenu();

            const juce::Point<int> size = content->narrowestSize();

            content->setSize(size.x, size.y);

            return content;
        }
    };

    ArsNovaUI::PopupWindowLauncher ornamentLauncher {
        "Ornaments",
        [this]() {
            auto content = std::make_unique<OrnamentWindow>(lookAndFeel, audioProcessor.document.ornamentLibraries, audioProcessor.document.canvasSettings,
                                                            audioProcessor.document.ornamentUndoManager, commandManager);

            const juce::Point<int> size = content->narrowestSize();

            content->setSize(size.x, size.y);

            return content;
        }
    };

    std::unique_ptr<NodeController>         nodeController = nullptr;
    std::unique_ptr<BottomBar>              bottomBar      = nullptr;
    std::unique_ptr<ArsNovaUI::DynamicPort> port           = nullptr;
    std::unique_ptr<TraversalMenu>          traversalMenu  = nullptr;
    std::unique_ptr<NodeMenu>               nodeMenu       = nullptr;
    std::unique_ptr<MenuArea>               menuArea       = nullptr;
    std::unique_ptr<CanvasFrame>            canvasFrame    = nullptr;

    int menuWidth = 0;

    float menuHeightRatio = 0.25f;

    const int minimumMenuWidth = juce::roundToInt(ArsNovaUI::Theme::barHeight * (MenuArea::menuBarWidthRatio + MenuArea::resizerWidthRatio));

    static constexpr int seedWidth             = 682;
    static constexpr int seedHeight            = 500;
    static constexpr int maximumWindowSide     = 8192;
    static constexpr int barCanvasGap          = ArsNovaUI::Theme::windowGutter;
    static constexpr int horizontalGutterCount = 3;
    static constexpr int verticalGutterCount   = 2;

    static constexpr float openingScale = 2.0f;

    static constexpr juce::CommandID togglePlaybackCommand = 1;

    juce::VBlankAttachment audioCommandFrames;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequenceTreeAudioProcessorEditor)
};
