module SequenceTree.Editor;

TransportControls::TransportControls(juce::UndoManager& undoManager, juce::AudioProcessorValueTreeState& parameters, bool standalone)
    : tempoParameter(*parameters.getParameter(SequenceTreeAudioProcessor::tempoParameterId)),
      syncParameter (*parameters.getParameter(SequenceTreeAudioProcessor::hostSyncParameterId)),
      tempoField    (undoManager)
{
    look = KitUI::ButtonPane::Look::Flat;

    configurePlayback(standalone);

    if (! standalone) {
        syncButton = &addButton(KitUI::IconLibrary::get().link, "Sync to host playhead", [this]() {
            const float syncValue = static_cast<float>(! syncButton->state.isSelected);

            sendToHost(syncParameter, syncValue);
        });
    }

    configureTempo();

    showParameters();
}

void TransportControls::showParameters()
{
    const float tempo = tempoParameter.convertFrom0to1(tempoParameter.getValue());

    const bool synced = syncParameter.getValue() >= 0.5f;

    if (! juce::exactlyEqual(tempo, shownTempo)) {
        shownTempo = tempo;

        tempoField.editor.boundValue.setValue(tempo);
    }

    if (syncButton != nullptr && syncButton->state.isSelected != synced) {
        syncButton->setSelected(synced);
    }
}

void TransportControls::configurePlayback(bool standalone)
{
    const auto& icons = KitUI::IconLibrary::get();

    playButton = &addButton(icons.play, "Play / Pause", [this]() {
        if (onPlayRequested) {
            onPlayRequested();
        }
    });

    playButton->state.look = KitUI::ButtonState::Look::Raised;

    playButton->onRightClick = [this]() {
        KitUI::ContextMenu menu;

        menu.addComponent(tempoField, KitUI::Theme::menuContentWidth, KitUI::Theme::popupMenuItemHeight);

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

void TransportControls::configureTempo()
{
    const KitUI::NumberRange tempoRange { .minimum = TraversalInfo::Settings::minimumTempoMultiplier, .maximum = TraversalInfo::Settings::maximumTempoMultiplier,
                                          .decimalPlaces = KitUI::ValueFormat::editableDecimalPlaces, .suffix = "x" };

    tempoField.label.setText("tempo", juce::dontSendNotification);

    tempoField.editor.setFormat(std::make_unique<KitUI::NumberFormat>(tempoRange));
    tempoField.editor.setTooltip("Tempo multiplier");

    tempoField.editor.onValueChange = [this]() {
        const double typedTempo = tempoField.editor.boundValue.getValue();

        const float tempoValue = static_cast<float>(typedTempo);

        if (juce::exactlyEqual(tempoValue, shownTempo)) {
            return;
        }

        shownTempo = tempoValue;

        sendToHost(tempoParameter, tempoValue);
    };
}

void TransportControls::sendToHost(juce::RangedAudioParameter& parameter, float value)
{
    const float normalisedValue = parameter.convertTo0to1(value);

    if (juce::exactlyEqual(parameter.getValue(), normalisedValue)) {
        return;
    }

    parameter.beginChangeGesture();
    parameter.setValueNotifyingHost(normalisedValue);
    parameter.endChangeGesture();
}
