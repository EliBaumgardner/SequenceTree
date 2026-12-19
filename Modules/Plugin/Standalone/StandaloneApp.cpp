#include "Plugin/Standalone/StandaloneApp.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_gui_basics/juce_gui_basics.h>

import SequenceTree.Core;
import SequenceTree.Editor;
import SequenceTree.Processor;
import std;

StandaloneApp::StandaloneApp()
{
    juce::PropertiesFile::Options options;

    options.applicationName     = juce::CharPointer_UTF8(JucePlugin_Name);
    options.filenameSuffix      = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    options.folderName          = "";

    appProperties.setStorageParameters(options);
}

const juce::String StandaloneApp::getApplicationName()
{
    return juce::CharPointer_UTF8(JucePlugin_Name);
}

const juce::String StandaloneApp::getApplicationVersion()
{
    return JucePlugin_VersionString;
}

bool StandaloneApp::moreThanOneInstanceAllowed()
{
    return true;
}

void StandaloneApp::anotherInstanceStarted(const juce::String&)
{
}

void StandaloneApp::initialise(const juce::String&)
{
    const juce::Colour windowColour = juce::LookAndFeel::getDefaultLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId);

    const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig;

    auto pluginHolder = std::make_unique<juce::StandalonePluginHolder>(appProperties.getUserSettings(), false, juce::String(), nullptr, channelConfig, false);

    mainWindow = std::make_unique<StandaloneWindow>(getApplicationName(), windowColour, std::move(pluginHolder));

    mainWindow->setVisible(true);
}

void StandaloneApp::shutdown()
{
    mainWindow = nullptr;

    appProperties.saveIfNeeded();
}

void StandaloneApp::systemRequestedQuit()
{
    const bool closedModalComponents = juce::ModalComponentManager::getInstance()->cancelAllModalComponents();

    if (closedModalComponents) {
        juce::Timer::callAfterDelay(modalCloseDelayMilliseconds, []() {
            juce::JUCEApplicationBase* const application = juce::JUCEApplicationBase::getInstance();

            if (application != nullptr) {
                application->systemRequestedQuit();
            }
        });

        return;
    }

    if (mainWindow == nullptr) {
        quit();

        return;
    }

    juce::AudioProcessor* const processor = mainWindow->getAudioProcessor();
    auto* const editor = dynamic_cast<SequenceTreeAudioProcessorEditor*>(processor->getActiveEditor());

    auto quitAfterSaving = [this]() {
        mainWindow->pluginHolder->savePluginState();

        quit();
    };

    if (editor == nullptr) {
        quitAfterSaving();

        return;
    }

    editor->workspace.titleBar.patchControls.leavePatch([this]() {
        storeLastSavedState();

        quit();
    });
}

void StandaloneApp::storeLastSavedState()
{
    juce::StandalonePluginHolder& holder = *mainWindow->pluginHolder;

    std::optional<juce::MemoryBlock> state;

    if (holder.processor != nullptr) {
        state = SequenceTreeAudioProcessor::lastSavedState(*holder.processor);
    }

    if (! state.has_value() || holder.settings == nullptr) {
        holder.savePluginState();

        return;
    }

    if (state->isEmpty()) {
        holder.settings->removeValue(filterStateKey);

        return;
    }

    holder.settings->setValue(filterStateKey, state->toBase64Encoding());
}

JUCE_CREATE_APPLICATION_DEFINE(StandaloneApp)
