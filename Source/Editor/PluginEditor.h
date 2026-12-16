#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "Processor/PluginProcessor.h"
#include "EditorWorkspace.h"
#include "NodeLimitWarning.h"
#include "DroppedNotesWarning.h"
#include "EditorCommandManager.h"
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <ArsNovaUI/PopupWindow.h>
#include <ArsNovaUI/ScaledView.h>

/*
    SequenceTreeAudioProcessorEditor manages the graph editor and its auxiliary windows.
    EditorWorkspace contains the canvas and editing controls. SequenceTreeAudioProcessor calls
    onStateRestored after loading a document so the editor can rebuild the graph.

    Closing the editor releases the workspace and auxiliary windows. The processor retains the
    document and playback state so the sequence can continue with the window closed.
*/

class SequenceTreeAudioProcessorEditor  : public juce::AudioProcessorEditor
{

public:

    SequenceTreeAudioProcessorEditor (SequenceTreeAudioProcessor&);
    ~SequenceTreeAudioProcessorEditor() override;

    void paint  (juce::Graphics&) override;
    void resized() override;

    void parentHierarchyChanged() override;
    void modifierKeysChanged   (const juce::ModifierKeys& modifiers) override;

    std::unique_ptr<juce::PropertiesFile> interfaceSettings;

    ArsNovaUI::CustomLookAndFeel lookAndFeel;
    EditorWorkspace              workspace;

private:

    void configureWindowSize  ();
    void updateResizeLimits   ();
    void wireCallbacks        ();
    void loadInterfaceSettings();

    std::unique_ptr<juce::Component> makeRulesWindow   ();
    std::unique_ptr<juce::Component> makeSettingsMenu  ();
    std::unique_ptr<juce::Component> makeOrnamentWindow();

    SequenceTreeAudioProcessor& audioProcessor;

    std::unique_ptr<ArsNovaUI::ScaledView> scaledView;

    NodeLimitWarning    nodeLimitWarning;
    DroppedNotesWarning droppedNotesWarning;

    EditorCommandManager commandManager;

    ArsNovaUI::PopupWindowLauncher traversalRulesLauncher;
    ArsNovaUI::PopupWindowLauncher settingsLauncher;
    ArsNovaUI::PopupWindowLauncher ornamentLauncher;

    juce::Component::SafePointer<juce::Component> keyListenerTarget;

    static constexpr int seedWidth  = 682;
    static constexpr int seedHeight = 500;

    static constexpr int maximumWindowSide = 8192;

    static constexpr int horizontalGutterCount = 3;
    static constexpr int verticalGutterCount   = 2;

    static constexpr float openingScale = 2.0f;

    juce::VBlankAttachment audioCommandFrames;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequenceTreeAudioProcessorEditor)
};
