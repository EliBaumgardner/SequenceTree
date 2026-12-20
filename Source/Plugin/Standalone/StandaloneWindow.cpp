#include "Plugin/Standalone/StandaloneWindow.h"

StandaloneWindow::StandaloneWindow(const juce::String& title, juce::Colour backgroundColour, std::unique_ptr<juce::StandalonePluginHolder> pluginHolder)
    : juce::StandaloneFilterWindow(title, backgroundColour, std::move(pluginHolder))
{
}

void StandaloneWindow::closeButtonPressed()
{
    juce::JUCEApplicationBase::getInstance()->systemRequestedQuit();
}
