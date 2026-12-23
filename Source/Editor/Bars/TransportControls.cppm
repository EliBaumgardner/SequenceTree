export module SequenceTree.Editor:TransportControls;

import "Libraries/JuceInterface.h";
import std;

/*
    TransportControls shows playback state in Titlebar. In the standalone app the play button
    requests a change from Titlebar. In a plug-in the host controls playback and the sync button
    lets the user follow the host playhead. Reset asks Titlebar to restart the traversals.

    A right click on play opens the tempo multiplier. The host can change tempo and host sync from
    any thread, so SequenceTreeAudioProcessorEditor calls TransportControls::showParameters once
    per display frame, and the controls read both parameters there on the message thread. Only an
    edit the user makes in the controls is sent to the host.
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
