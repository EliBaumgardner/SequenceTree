module;

#include "Core/TrustedNonblocking.h"

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;
import std;

SequenceTreeAudioProcessor::SequenceTreeAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      valueTreeState(*this, nullptr, "STATE", createParameterLayout())
{
    document.stateCopy.buildState = [this] {
        const juce::ValueTree parameters = valueTreeState.copyState();

        return document.createState(parameters);
    };

    document.stateCopy.handleAsyncUpdate();

    document.unsavedChanges.addChangeListener(this);

    snapshots.publishActiveTraversalRule();
}

SequenceTreeAudioProcessor::~SequenceTreeAudioProcessor()
{
    document.unsavedChanges.removeChangeListener(this);
}

void SequenceTreeAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    playback.prepare(sampleRate);

    hostMidiReserve.ensureSize(NoteBudget::hostReserveBytes);

    hostMidiReserveOwed = true;

    hostReadings.sampleRate.store(sampleRate);
    hostReadings.preparedBlockSize.store(samplesPerBlock);
}

void SequenceTreeAudioProcessor::releaseResources()
{
    playback.releaseNotes();
}

bool SequenceTreeAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const juce::AudioChannelSet mainOutput = layouts.getMainOutputChannelSet();

    return mainOutput == juce::AudioChannelSet::mono() || mainOutput == juce::AudioChannelSet::stereo();
}

void SequenceTreeAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    TRUSTED_NONBLOCKING(juce::ScopedNoDenormals noDenormals);

    const BlockScope blockScope { snapshots };

    const Snapshot*            snap     = blockScope.snapshot;
    juce::AudioPlayHead* const playHead = getPlayHead();

    const int numSamples = buffer.getNumSamples();
    const int transpose  = juce::roundToInt(transposeParameter.load());

    float tempo = tempoParameter.load();

    if (juce::approximatelyEqual(tempo, 1.0f)) {
        tempo = 1.0f;
    }

    const float velocity = velocityParameter.load();

    const bool followsHost  = wrapperType != wrapperType_Standalone;
    const bool syncedToHost = hostSyncParameter.load() >= 0.5f;

    const bool offline      = isNonRealtime();

    const PlaybackEngine::BlockInfo block { .playHead = playHead, .tempoParameter = tempo, .velocityParameter = velocity, .numSamples = numSamples,
                                            .transpose = transpose, .followsHost = followsHost, .syncedToHost = syncedToHost, .offline = offline };

    TRUSTED_NONBLOCKING(buffer.clear());
    TRUSTED_NONBLOCKING(midiMessages.clear());

    if (hostMidiReserveOwed) {
        TRUSTED_NONBLOCKING(midiMessages.swapWith(hostMidiReserve));

        hostMidiReserveOwed = false;
    }

    if (numSamples == 0) {
        return;
    }

    playback.processBlock(snap, midiMessages, block);

    hostReadings.lastBlockSize.store(numSamples);
    hostReadings.hostBpm.store(playback.tempoInfo.hostBpm);

    hostReadings.blocksProcessed.fetch_add(1);

    if (! offline) {
        virtualMidiOutput.mirrorBlock(midiMessages, numSamples, playback.tempoInfo.currentSampleRate);
    }
}

void SequenceTreeAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    TraversalSession& session = playback.traversalSession;

    const auto discardRequest = [](const EditorCommands::Preview&) {};

    buffer.clear();
    midiMessages.clear();

    if (hostMidiReserveOwed) {
        midiMessages.swapWith(hostMidiReserve);

        hostMidiReserveOwed = false;
    }

    playback.noteBudget.sampleOffset = 0;
    playback.noteBudget.blockBytes   = 0;

    for (const auto& noteOff : playback.pendingNoteOffs) {
        midiMessages.addEvent(noteOff, 0);
    }

    playback.pendingNoteOffs.clear();

    session.suspendActiveNotes(midiMessages);

    for (auto& note : playback.previewEventManager.scheduler.activeNotes) {
        playback.previewEventManager.scheduler.sendNoteOff(note, midiMessages, 0);
    }

    session.previewRequests.drain(discardRequest);

    playback.previewEventManager.scheduler.clear();
    playback.previewEventManager.dispatcher.flagScheduler.clear();
    session.previewTraversals.clear();

    playback.tempoInfo.expectedPpq.reset();

    if (!isNonRealtime()) {
        virtualMidiOutput.mirrorBlock(midiMessages, buffer.getNumSamples(), playback.tempoInfo.currentSampleRate);
    }
}

juce::AudioProcessorEditor* SequenceTreeAudioProcessor::createEditor()
{
    return nullptr;
}

bool SequenceTreeAudioProcessor::hasEditor() const
{
    return false;
}

bool SequenceTreeAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool SequenceTreeAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool SequenceTreeAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

const juce::String SequenceTreeAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

double SequenceTreeAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int SequenceTreeAudioProcessor::getNumPrograms()
{
    return 1;
}

int SequenceTreeAudioProcessor::getCurrentProgram()
{
    return 0;
}

void SequenceTreeAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String SequenceTreeAudioProcessor::getProgramName (int index)
{
    return "Default";
}

void SequenceTreeAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

void SequenceTreeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const bool onMessageThread = juce::MessageManager::getInstance()->isThisTheMessageThread();

    juce::ValueTree state;

    if (onMessageThread) {
        applyRestoredState();
    }

    {
        const juce::ScopedLock lock(restoreLock);

        state = pendingRestoreState;
    }

    if (! state.isValid() && onMessageThread) {
        const juce::ValueTree parameters = valueTreeState.copyState();

        state = document.createState(parameters);
    }

    if (! state.isValid()) {
        state = stateForOtherThreads();
    }

    std::unique_ptr<juce::XmlElement> xml(state.createXml());

    if (xml == nullptr) {
        return;
    }

    const juce::String stateText = juce::JSON::toString(StateJson::toVar(*xml));

    destData.replaceAll(stateText.toRawUTF8(), stateText.getNumBytesAsUTF8());
}

void SequenceTreeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const juce::ScopedLock lock(restoreLock);

    loadError.clear();

    if (sizeInBytes < 0) {
        loadError = "Invalid saved state size.";

        return;
    }

    if (data == nullptr || sizeInBytes == 0) {
        pendingRestoreState = juce::ValueTree(ValueTreeIdentifiers::NodeMap);
    }
    else if (! readSavedState(data, sizeInBytes)) {
        return;
    }

    if (juce::MessageManager::getInstance()->isThisTheMessageThread()) {
        applyRestoredState();
        return;
    }

    juce::WeakReference<SequenceTreeAudioProcessor> safeThis (this);

    juce::MessageManager::callAsync([safeThis]() mutable {
        if (safeThis != nullptr) {
            safeThis->applyRestoredState();
        }
    });
}

void SequenceTreeAudioProcessor::applyRestoredState()
{
    juce::ValueTree restoredTree;

    {
        const juce::ScopedLock lock(restoreLock);

        restoredTree = pendingRestoreState;
    }

    if (!restoredTree.isValid()) {
        return;
    }

    document.restore(restoredTree);

    rtGraphBuilder.rebuildAllGraphs();

    document.undoManager.clearUndoHistory();
    document.ornamentUndoManager.clearUndoHistory();

    snapshots.publishActiveTraversalRule();

    if (snapshots.getPublished() != nullptr) {
        playback.resetAtGeneration.store(snapshots.getPublished()->generation);
    }

    document.stateCopy.handleAsyncUpdate();

    {
        const juce::ScopedLock lock(restoreLock);

        if (pendingRestoreState == restoredTree) {
            pendingRestoreState = juce::ValueTree();
        }
    }

    if (onStateRestored) {
        onStateRestored();
    }

    document.unsavedChanges.setHasChanges(false);
}

juce::String SequenceTreeAudioProcessor::loadPatchData(const juce::MemoryBlock& data)
{
    const juce::ScopedLock lock(restoreLock);

    if (data.isEmpty() || data.getSize() > std::numeric_limits<int>::max()) {
        return "The patch size is invalid.";
    }

    const int size = static_cast<int>(data.getSize());

    setStateInformation(data.getData(), size);

    return loadError;
}

bool SequenceTreeAudioProcessor::savePatchFile()
{
    const PatchProperties patchProperties(document.patch);

    const juce::String storedPatchFile = patchProperties.patchFile;

    const juce::File patchFile(storedPatchFile);

    juce::MemoryBlock patchState;

    getStateInformation(patchState);

    if (!patchFile.hasFileExtension(StateJson::patchExtension) || patchFile.isSymbolicLink()
        || patchFile.getParentDirectory().createDirectory().failed()) {
        return false;
    }

    const bool written = patchFile.replaceWithData(patchState.getData(), patchState.getSize());

    if (written) {
        document.unsavedChanges.setHasChanges(false);

        document.recentPatches.record(patchFile);

        document.workspaceSync.relocate();
    }

    return written;
}

std::optional<juce::MemoryBlock> SequenceTreeAudioProcessor::lastSavedState(juce::AudioProcessor& audioProcessor)
{
    auto* const processor = dynamic_cast<SequenceTreeAudioProcessor*>(&audioProcessor);

    if (processor == nullptr) {
        return std::nullopt;
    }

    const PatchProperties patchProperties(processor->document.patch);

    const juce::File patchFile(patchProperties.patchFile.get());

    juce::MemoryBlock state;

    if (! processor->document.unsavedChanges.hasChanges.load()) {
        processor->getStateInformation(state);

        return state;
    }

    if (patchFile.existsAsFile() && ! patchFile.loadFileAsData(state)) {
        state.reset();
    }

    return state;
}

void SequenceTreeAudioProcessor::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (document.unsavedChanges.hasChanges.load()) {
        const ChangeDetails stateChanged = ChangeDetails().withNonParameterStateChanged(true);

        updateHostDisplay(stateChanged);
    }
}

juce::ValueTree SequenceTreeAudioProcessor::stateForOtherThreads()
{
    StateCopy& stateCopy = document.stateCopy;

    const juce::ValueTree parameters = valueTreeState.copyState();

    const juce::Identifier parametersType = parameters.getType();

    juce::ValueTree latestCopy;

    if (stateCopy.changes.load() != stateCopy.copiedChanges.load()) {
        stateCopy.refreshed.reset();

        stateCopy.triggerAsyncUpdate();

        stateCopy.refreshed.wait(StateCopy::refreshWaitMs);
    }

    {
        const juce::ScopedLock copyLock(stateCopy.lock);

        latestCopy = stateCopy.latest;
    }

    juce::ValueTree state           = latestCopy.createCopy();
    juce::ValueTree staleParameters = state.getChildWithName(parametersType);

    staleParameters.copyPropertiesAndChildrenFrom(parameters, nullptr);

    return state;
}

bool SequenceTreeAudioProcessor::acceptsRestoredTree(const juce::ValueTree& restoredTree)
{
    const int savedSchemaVersion = restoredTree.getProperty(ValueTreeIdentifiers::SchemaVersion, 0);

    if (savedSchemaVersion > PluginDocument::schemaVersion) {
        loadError = "The saved state was made by a newer version of SequenceTree.";

        return false;
    }

    juce::ValueTree restoredNodeMap = restoredTree;

    if (restoredTree.getType() == ValueTreeIdentifiers::PluginState) {
        restoredNodeMap = restoredTree.getChildWithName(ValueTreeIdentifiers::NodeMap);
    }

    if (restoredNodeMap.getType() != ValueTreeIdentifiers::NodeMap) {
        loadError = "This file is not a SequenceTree patch.";

        return false;
    }

    const juce::String nodeMapProblem = GraphState::findNodeMapProblem(restoredNodeMap);

    if (nodeMapProblem.isNotEmpty()) {
        loadError = "The saved state is inconsistent. " + nodeMapProblem;

        return false;
    }

    return true;
}

bool SequenceTreeAudioProcessor::readSavedState(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState = StateJson::read(data, sizeInBytes);

    if (xmlState == nullptr && StateJson::legacyXmlWithinLimits(data, sizeInBytes)) {
        xmlState = getXmlFromBinary(data, sizeInBytes);
    }

    if (xmlState == nullptr) {
        loadError = "The saved state could not be read. It is not a SequenceTree patch, or it is damaged.";

        return false;
    }

    juce::ValueTree restoredTree = juce::ValueTree::fromXml(*xmlState);

    if (! restoredTree.isValid()) {
        loadError = "The saved state could not be read. It is not a SequenceTree patch, or it is damaged.";

        return false;
    }

    if (! acceptsRestoredTree(restoredTree)) {
        return false;
    }

    const juce::ValueTree restoredParameters = restoredTree.getChildWithName(valueTreeState.state.getType());

    if (restoredTree.getType() == ValueTreeIdentifiers::PluginState && restoredParameters.isValid()) {
        valueTreeState.replaceState(restoredParameters.createCopy());
    }

    pendingRestoreState = restoredTree;

    return true;
}

juce::AudioProcessorValueTreeState::ParameterLayout SequenceTreeAudioProcessor::createParameterLayout()
{
    juce::NormalisableRange<float> tempoRange { static_cast<float>(TraversalInfo::Settings::minimumTempoMultiplier),
                                                static_cast<float>(TraversalInfo::Settings::maximumTempoMultiplier) };
    tempoRange.setSkewForCentre(1.0f);

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { tempoParameterId, parameterVersion },
                                                           "Tempo Multiplier", tempoRange, 1.0f,
                                                           juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float value, int) {
                                                               return juce::String(value, 2);
                                                           })));

    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { velocityParameterId, parameterVersion },
                                                         "Velocity", NodeInfo::silentMidiVelocity, NodeInfo::maximumMidiVelocity, NodeInfo::maximumMidiVelocity));

    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { transposeParameterId, parameterVersion },
                                                         "Transpose", minimumGlobalTranspose, maximumGlobalTranspose, 0));

    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { hostSyncParameterId, parameterVersion }, "Sync To Host", true));

    return layout;
}
