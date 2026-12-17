module;

#include <functional>
#include <memory>

export module SequenceTree.Editor:TransportControls;

import SequenceTree.Interface;

/*
    TransportControls shows playback state in Titlebar. In the standalone app the play button
    requests a change from Titlebar. In a plug-in the host controls playback and the sync button
    lets the user follow the host playhead. Reset asks Titlebar to restart the traversals.

    A right click on play opens the tempo multiplier. Parameter attachments keep tempo and
    host sync in step with changes from the host and edits in the controls.
*/

class TransportControls : public ArsNovaUI::ButtonPane
{
public:

    TransportControls(juce::UndoManager& undoManager, juce::AudioProcessorValueTreeState& parameters, bool standalone);

    std::function<void()> onPlayRequested;
    std::function<void()> onResetRequested;

    ArsNovaUI::IconButton* playButton = nullptr;

private:

    void configurePlayback(bool standalone);
    void configureHostSync(juce::RangedAudioParameter& parameter);
    void configureTempo   (juce::RangedAudioParameter& parameter);

    ArsNovaUI::MenuFieldRow tempoField;

    ArsNovaUI::IconButton* syncButton = nullptr;

    std::unique_ptr<juce::ParameterAttachment> tempoAttachment;
    std::unique_ptr<juce::ParameterAttachment> syncAttachment;
};
