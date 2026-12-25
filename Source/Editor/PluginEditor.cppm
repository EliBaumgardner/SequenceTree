export module SequenceTree.Editor:PluginEditor;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import std;

import :EditorCommandManager;
import :EditorWorkspace;
import :PlaybackWarnings;

/*
    SequenceTreeAudioProcessorEditor owns the graph workspace and the windows for editing the
    processor's patch. The host can load a patch while the editor is closed. Each new editor
    builds its views from the current document, listens for later restores and disconnects before
    those views disappear.
*/

export class SequenceTreeAudioProcessorEditor  : public juce::AudioProcessorEditor
{

public:

    SequenceTreeAudioProcessorEditor (SequenceTreeAudioProcessor&, KitUI::TerminalSession& projectTerminal);
    ~SequenceTreeAudioProcessorEditor() override;

    void paint  (juce::Graphics&) override;
    void resized() override;

    void parentHierarchyChanged() override;
    void modifierKeysChanged   (const juce::ModifierKeys& modifiers) override;

    std::unique_ptr<juce::PropertiesFile> interfaceSettings;

    KitUI::CustomLookAndFeel lookAndFeel;
    EditorWorkspace          workspace;

private:

    void configureWindowSize  ();
    void updateResizeLimits   ();
    void wireCallbacks        ();
    void loadInterfaceSettings();

    std::unique_ptr<juce::Component> makeRulesWindow   ();
    std::unique_ptr<juce::Component> makeSettingsMenu  ();
    std::unique_ptr<juce::Component> makeOrnamentWindow();

    SequenceTreeAudioProcessor& audioProcessor;
    KitUI::TerminalSession&     projectTerminal;

    std::unique_ptr<KitUI::ScaledView> scaledView;

    PlaybackWarnings playbackWarnings;

    EditorCommandManager commandManager;

    KitUI::PopupWindowLauncher traversalRulesLauncher;
    KitUI::PopupWindowLauncher settingsLauncher;
    KitUI::PopupWindowLauncher ornamentLauncher;

    juce::Component::SafePointer<juce::Component> keyListenerTarget;

    static constexpr int seedWidth  = 682;
    static constexpr int seedHeight = 500;

    static constexpr int maximumWindowSide = 8192;

    static constexpr int horizontalGutterCount = 3;
    static constexpr int verticalGutterCount   = 2;

    static constexpr float openingScale = 2.0f;

    juce::VBlankAttachment audioCommandFrames;

    std::optional<JuceKit::TreeWatcher> nodeMapWatcher;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SequenceTreeAudioProcessorEditor)
};
