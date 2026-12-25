export module SequenceTree.Editor:TransportControls;

import "JuceKit/JuceInterface.h";
import JuceKit.Core;
import std;

/*
    TransportControls lets the user set the tempo and see whether the sequence is playing. In the
    standalone app the Play button starts or pauses the sequence. In the plugin the host controls
    playback, so the button shows the host's state and the sync switch determines whether the
    sequence follows jumps in the host's playhead.
*/

class TransportControls : public KitUI::ButtonPane
{
public:

    TransportControls(juce::UndoManager& undoManager, juce::AudioProcessorValueTreeState& parameters, bool standalone);

    void showParameters();

    std::function<void()> onPlayRequested;
    std::function<void()> onResetRequested;

    KitUI::IconButton* playButton = nullptr;

private:

    void configurePlayback(bool standalone);
    void configureTempo   ();

    static void sendToHost(juce::RangedAudioParameter& parameter, float value);

    juce::RangedAudioParameter& tempoParameter;
    juce::RangedAudioParameter& syncParameter;

    KitUI::MenuFieldRow tempoField;

    KitUI::IconButton* syncButton = nullptr;

    float shownTempo = 0.0f;
};
