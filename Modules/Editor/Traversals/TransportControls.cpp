module;

#include <cstddef>
#include <functional>
#include <memory>
#include <utility>

module SequenceTree.Editor;

import SequenceTree.Core;
import SequenceTree.Interface;
import SequenceTree.Processor;

TransportControls::TransportControls(juce::UndoManager& undoManager, juce::AudioProcessorValueTreeState& parameters, bool standalone)
    : tempoField(undoManager)
{
    auto& tempo = *parameters.getParameter(SequenceTreeAudioProcessor::tempoParameterId);

    look = ArsNovaUI::ButtonPane::Look::Flat;

    configurePlayback(standalone);

    if (!standalone) {
        auto& sync = *parameters.getParameter(SequenceTreeAudioProcessor::hostSyncParameterId);

        configureHostSync(sync);
    }

    configureTempo(tempo);
}

void TransportControls::configurePlayback(bool standalone)
{
    const auto& icons = ArsNovaUI::IconLibrary::get();

    playButton = &addButton(icons.play, "Play / Pause", [this]() {
        if (onPlayRequested) {
            onPlayRequested();
        }
    });

    playButton->state.look = ArsNovaUI::ButtonState::Look::Raised;

    playButton->onRightClick = [this]() {
        ArsNovaUI::ContextMenu menu;

        menu.addComponent(tempoField, ArsNovaUI::Theme::menuContentWidth, ArsNovaUI::Theme::popupMenuItemHeight);

        menu.show(*playButton);
    };

    if (!standalone) {
        playButton->onClick = nullptr;

        playButton->setTooltip("Follows host transport");
    }

    addButton(icons.skipBack, "Reset", [this]() {
        if (onResetRequested) {
            onResetRequested();
        }
    });
}

void TransportControls::configureHostSync(juce::RangedAudioParameter& parameter)
{
    const auto& icons = ArsNovaUI::IconLibrary::get();

    syncButton = &addButton(icons.link, "Sync to host playhead", [this]() {
        const float syncValue = static_cast<float>(!syncButton->state.isSelected);

        syncAttachment->setValueAsCompleteGesture(syncValue);
    });

    syncAttachment = std::make_unique<juce::ParameterAttachment>(parameter, [this](float synced) {
        const bool followsHost = synced >= 0.5f;

        syncButton->setSelected(followsHost);
    });

    syncAttachment->sendInitialUpdate();
}

void TransportControls::configureTempo(juce::RangedAudioParameter& parameter)
{
    auto tempoFormat = std::make_unique<ArsNovaUI::NumberFormat>(TraversalInfo::Settings::minimumTempoMultiplier, TraversalInfo::Settings::maximumTempoMultiplier,
                                                                 ArsNovaUI::ValueFormat::editableDecimalPlaces);

    tempoFormat->suffix = "x";

    tempoField.label.setText("tempo", juce::dontSendNotification);

    tempoField.editor.setFormat(std::move(tempoFormat));
    tempoField.editor.setTooltip("Tempo multiplier");

    tempoAttachment = std::make_unique<juce::ParameterAttachment>(parameter,
        [this](float tempoMultiplier) { tempoField.editor.boundValue.setValue(tempoMultiplier); });

    tempoField.editor.onValueChange = [this]() {
        const double typedTempo = tempoField.editor.boundValue.getValue();

        const float tempoValue = static_cast<float>(typedTempo);

        tempoAttachment->setValueAsCompleteGesture(tempoValue);
    };

    tempoAttachment->sendInitialUpdate();
}
