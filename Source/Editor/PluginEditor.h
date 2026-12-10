#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Processor/PluginProcessor.h"
#include "Editor/Canvas/NodeCanvas.h"
#include "Editor/Canvas/CanvasFrame.h"
#include "Editor/Canvas/NodeLimitWarning.h"
#include "Editor/Canvas/DroppedNotesWarning.h"
#include "Editor/Canvas/Gestures/NodeController.h"
#include "Editor/Canvas/Gestures/NotePreviewGestures.h"
#include "Editor/Canvas/GraphDocument.h"
#include "Editor/Nodes/Node.h"
#include "Editor/Bars/Titlebar.h"
#include "Editor/Bars/BottomBar.h"
#include "Editor/Menus/MenuArea.h"
#include "Editor/Menus/TraversalMenu.h"
#include "Editor/Menus/NodeMenu.h"
#include "EditorCommandManager.h"
#include <ArsNovaUI/Canvas/DynamicPort.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/PopupWindow.h>
#include <ArsNovaUI/ScaledView.h>

/*
    The plugin's window, which exists only while it is open. It builds every part of the interface -
    the canvas and its mouse routing, the bars, the side menus and the frame - gives each the parts
    of the processor it uses, and owns the rules, settings and ornament windows, which it opens
    through OwnedWindows so they stay in front of the window it sits in. Once per display
    frame it shows playback on the canvas and follows play and stop. Its keyboard shortcuts belong to
    EditorCommandManager, whose key mappings it attaches to whichever window it sits in.

    Every part is declared after the parts it holds on to, so the parts are built in that order and
    taken down in the reverse order. It holds only views and input: the processor owns everything the
    sound needs, so closing the window does not affect playback.
*/

class SequenceTreeAudioProcessorEditor  : public juce::AudioProcessorEditor
{

public:

    SequenceTreeAudioProcessorEditor (SequenceTreeAudioProcessor&);
    ~SequenceTreeAudioProcessorEditor() override;

    void paint  (juce::Graphics&) override;
    void resized() override;

    void parentHierarchyChanged() override;

    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    juce::Component              workspace;
    GraphDocument                graphDocument;
    NotePreviewGestures          notePreviewGestures;
    NodeCanvas                   nodeCanvas;
    NodeController               nodeController;
    ArsNovaUI::DynamicPort       port;

    TraversalMenu traversalMenu;
    NodeMenu      nodeMenu;

    MenuArea    menuArea;
    Titlebar    titleBar;
    BottomBar   bottomBar;
    CanvasFrame canvasFrame;

private:

    void configureWindowSize  ();
    void updateResizeLimits   ();
    void wireCallbacks        ();
    void loadInterfaceSettings();

    std::unique_ptr<juce::Component> makeRulesWindow   ();
    std::unique_ptr<juce::Component> makeSettingsMenu  ();
    std::unique_ptr<juce::Component> makeOrnamentWindow();

    SequenceTreeAudioProcessor& audioProcessor;

    std::unique_ptr<juce::PropertiesFile>  interfaceSettings;
    std::unique_ptr<ArsNovaUI::ScaledView> scaledView;

    NodeLimitWarning    nodeLimitWarning;
    DroppedNotesWarning droppedNotesWarning;

    EditorCommandManager commandManager;

    ArsNovaUI::PopupWindowLauncher traversalRulesLauncher;
    ArsNovaUI::PopupWindowLauncher settingsLauncher;
    ArsNovaUI::PopupWindowLauncher ornamentLauncher;

    juce::Component::SafePointer<juce::Component> keyListenerTarget;

    int menuWidth = 0;

    const int minimumMenuWidth = juce::roundToInt(ArsNovaUI::Theme::barHeight * (MenuArea::menuBarWidthRatio + MenuArea::resizerWidthRatio));

    static constexpr int seedWidth  = 682;
    static constexpr int seedHeight = 500;

    static constexpr int maximumWindowSide = 8192;
    static constexpr int barCanvasGap      = ArsNovaUI::Theme::windowGutter;

    static constexpr int horizontalGutterCount = 3;
    static constexpr int verticalGutterCount   = 2;

    static constexpr float openingScale = 2.0f;

    juce::VBlankAttachment audioCommandFrames;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequenceTreeAudioProcessorEditor)
};
