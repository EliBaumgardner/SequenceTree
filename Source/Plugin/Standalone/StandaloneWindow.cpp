module SequenceTree.Standalone;

StandaloneWindow::StandaloneWindow(const juce::String& title, juce::Colour backgroundColour, std::unique_ptr<juce::StandalonePluginHolder> pluginHolder)
    : juce::StandaloneFilterWindow(title, backgroundColour, std::move(pluginHolder))
{
}

void StandaloneWindow::closeButtonPressed()
{
    juce::JUCEApplicationBase::getInstance()->systemRequestedQuit();
}

void StandaloneWindow::buttonClicked(juce::Button* button)
{
    const juce::Component::SafePointer<StandaloneWindow> safeThis(this);

    const juce::PopupMenu::Options placement = juce::PopupMenu::Options().withTargetComponent(button);

    juce::PopupMenu menu;

    menu.addItem("Audio/MIDI Settings...", [safeThis]() {
        if (safeThis != nullptr) {
            safeThis->pluginHolder->showAudioSettingsDialog();
        }
    });

    menu.showMenuAsync(placement);
}
