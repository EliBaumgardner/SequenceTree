module SequenceTree.Processor;

import "JuceKit/TrustedNonblocking.h";

SequenceTreeAudioProcessor::SequenceTreeAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      valueTreeState(*this, nullptr, "STATE", createParameterLayout())
{
    document.stateCopy.buildState = [this] {
        const juce::ValueTree parameters = valueTreeState.copyState();

        return document.createState(parameters);
    };

    document.stateCopy.handleAsyncUpdate();

    parameterWatcher.emplace(document.patchFiles.unsavedChanges, valueTreeState.state);

    document.patchFiles.unsavedChanges.addChangeListener(this);

    activeRule.publishActiveTraversalRule();
}

SequenceTreeAudioProcessor::~SequenceTreeAudioProcessor()
{
    document.patchFiles.unsavedChanges.removeChangeListener(this);
}

void SequenceTreeAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    playback.prepare(sampleRate);

    virtualMidiOutput.openPort();

    hostMidiReserve.ensureSize(NoteBudget::hostReserveBytes);

    hostMidiReserveOwed = true;

    hostReadings.recordPrepare(sampleRate, samplesPerBlock);
}

void SequenceTreeAudioProcessor::releaseResources()
{
    playback.releaseNotes();

    virtualMidiOutput.releaseHeldNotes();
}

void SequenceTreeAudioProcessor::reset() noexcept [[clang::nonblocking]]
{
    virtualMidiOutput.releaseHeldNotes();
}

bool SequenceTreeAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const juce::AudioChannelSet mainOutput = layouts.getMainOutputChannelSet();

    return mainOutput == juce::AudioChannelSet::mono() || mainOutput == juce::AudioChannelSet::stereo();
}

void SequenceTreeAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    TRUSTED_NONBLOCKING(juce::ScopedNoDenormals noDenormals);

    const JuceKit::SnapshotPublisher<Snapshot>::BlockScope blockScope { snapshots.handOff };

    const Snapshot*            snap     = blockScope.snapshot;
    juce::AudioPlayHead* const playHead = getPlayHead();

    const int numSamples = buffer.getNumSamples();
    const int transpose  = juce::roundToInt(transposeParameter.load());

    const float velocity = velocityParameter.load();

    const bool followsHost  = wrapperType != wrapperType_Standalone;
    const bool syncedToHost = hostSyncParameter.load() >= 0.5f;
    const bool offline      = isNonRealtime();

    float tempo = tempoParameter.load();

    if (juce::approximatelyEqual(tempo, 1.0f)) {
        tempo = 1.0f;
    }

    const PlaybackEngine::BlockInfo block { .playHead = playHead, .tempoParameter = tempo, .velocityParameter = velocity, .numSamples = numSamples,
                                           .transpose = transpose,  .followsHost = followsHost, .syncedToHost = syncedToHost, .offline = offline };

    TRUSTED_NONBLOCKING(buffer.clear());

    beginHostMidi(midiMessages);

    if (numSamples == 0) {
        return;
    }

    playback.processBlock(snap, midiMessages, block);

    hostReadings.recordBlock(numSamples, playback.tempoInfo.hostBpm);

    if (offline) {
        virtualMidiOutput.releaseHeldNotes();
    }
    else {
        virtualMidiOutput.mirrorBlock(midiMessages, numSamples, playback.tempoInfo.currentSampleRate);
    }
}

void SequenceTreeAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    TRUSTED_NONBLOCKING(buffer.clear());

    beginHostMidi(midiMessages);

    playback.processBypassed(midiMessages);

    if (isNonRealtime()) {
        virtualMidiOutput.releaseHeldNotes();
    }
    else {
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
    const bool onMessageThread = juce::MessageManager::existsAndIsCurrentThread();

    juce::ValueTree state;

    if (onMessageThread) {
        applyRestoredState();

        document.workspaceSync.readRules(ProjectWorkspaceSync::ReadTiming::WhenSettled);
    }

    {
        const juce::ScopedLock lock(restoreLock);

        const bool keepsRefusedState = ! refusedState.bytes.isEmpty() && refusedState.changesWhenRefused == document.stateCopy.changes.load();

        if (keepsRefusedState) {
            destData = refusedState.bytes;

            return;
        }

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
    const juce::Result result = loadState(data, sizeInBytes, std::nullopt);

    const juce::String notice = result.getErrorMessage() + "\n\nThe project still holds what it stored. Saving the project keeps it, until this patch is edited or another one is opened.";

    juce::WeakReference<SequenceTreeAudioProcessor> safeThis (this);

    if (result.wasOk() || data == nullptr || sizeInBytes <= 0) {
        return;
    }

    const std::size_t byteCount = static_cast<std::size_t>(sizeInBytes);

    {
        const juce::ScopedLock lock(restoreLock);

        refusedState.bytes.replaceAll(data, byteCount);

        refusedState.changesWhenRefused = document.stateCopy.changes.load();
    }

    if (juce::MessageManager::existsAndIsCurrentThread()) {
        refusedStateNotice = notice;

        return;
    }

    juce::MessageManager::callAsync([safeThis, notice]() mutable {
        if (safeThis != nullptr) {
            safeThis->refusedStateNotice = notice;
        }
    });
}

void SequenceTreeAudioProcessor::applyRestoredState()
{
    juce::ValueTree restoredTree;

    juce::String restoredVersion;

    {
        const juce::ScopedLock lock(restoreLock);

        restoredTree    = pendingRestoreState;
        restoredVersion = pendingRestoreVersion;
    }

    if (!restoredTree.isValid()) {
        return;
    }

    const juce::ValueTree restoredPatch = restoredTree.getChildWithName(JuceKit::PatchIdentifiers::Patch);

    refusedStateNotice.clear();

    {
        const AudioSnapshotPublisher::RestoreScope restore(snapshots);

        document.restore(restoredTree);

        rtGraphBuilder.rebuildAllGraphs();

        activeRule.finishRestore();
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

    document.patchFiles.finishRestore(restoredPatch, restoredVersion);

    restoredWithUnsavedWork = document.patchFiles.unsavedChanges.hasChanges.load();
}

juce::String SequenceTreeAudioProcessor::loadPatchData(const juce::MemoryBlock& data, const juce::File& file)
{
    if (data.isEmpty() || data.getSize() > std::numeric_limits<int>::max()) {
        return "The patch size is invalid.";
    }

    const int size = static_cast<int>(data.getSize());

    return loadState(data.getData(), size, file).getErrorMessage();
}

JuceKit::PatchFiles::WriteResult SequenceTreeAudioProcessor::savePatchFile(JuceKit::PatchFiles::Replacing replacing)
{
    juce::MemoryBlock patchState;

    getStateInformation(patchState);

    const JuceKit::PatchFiles::WriteResult result = document.patchFiles.write(patchState, replacing);

    if (result == JuceKit::PatchFiles::WriteResult::Written) {
        document.workspaceSync.relocate();
    }

    return result;
}

void SequenceTreeAudioProcessor::clearState()
{
    for (juce::AudioProcessorParameter* parameter : getParameters()) {
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    }

    setStateInformation(nullptr, 0);
}

std::optional<juce::MemoryBlock> SequenceTreeAudioProcessor::lastSavedState(juce::AudioProcessor& audioProcessor)
{
    auto* const processor = dynamic_cast<SequenceTreeAudioProcessor*>(&audioProcessor);

    if (processor == nullptr) {
        return std::nullopt;
    }

    const juce::File patchFile = processor->document.patchFiles.currentFile();

    juce::MemoryBlock state;

    if (! processor->document.patchFiles.unsavedChanges.hasChanges.load()) {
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
    const bool changedByRestore = std::exchange(restoredWithUnsavedWork, false);

    if (document.patchFiles.unsavedChanges.hasChanges.load() && ! changedByRestore) {
        const ChangeDetails stateChanged = ChangeDetails().withNonParameterStateChanged(true);

        updateHostDisplay(stateChanged);
    }
}

void SequenceTreeAudioProcessor::beginHostMidi(juce::MidiBuffer& midiMessages) noexcept [[clang::nonblocking]]
{
    TRUSTED_NONBLOCKING(midiMessages.clear());

    if (hostMidiReserveOwed) {
        TRUSTED_NONBLOCKING(midiMessages.swapWith(hostMidiReserve));

        hostMidiReserveOwed = false;
    }
}

juce::ValueTree SequenceTreeAudioProcessor::stateForOtherThreads()
{
    const juce::ValueTree parameters = valueTreeState.copyState();

    const bool hasUnsavedChanges = document.patchFiles.unsavedChanges.hasChanges.load();

    juce::ValueTree state           = document.stateCopy.copyForOtherThread();
    juce::ValueTree staleParameters = state.getChildWithName(parameters.getType());

    StateProperties staleState(state);

    staleParameters.copyPropertiesAndChildrenFrom(parameters, JuceKit::Edit::untracked);

    staleState.editedSinceSave.setValue(hasUnsavedChanges, JuceKit::Edit::untracked);

    return state;
}

juce::Result SequenceTreeAudioProcessor::loadState(const void* data, int sizeInBytes, const std::optional<juce::File>& openedFile)
{
    juce::ValueTree restoredTree(ValueTreeIdentifiers::NodeMap);

    juce::Result result = juce::Result::ok();

    juce::String stateVersion;

    if (sizeInBytes < 0) {
        result = juce::Result::fail("Invalid saved state size.");
    }
    else if (data != nullptr && sizeInBytes > 0) {
        const std::size_t byteCount = static_cast<std::size_t>(sizeInBytes);

        const juce::MemoryBlock stateBytes(data, byteCount);

        stateVersion = JuceKit::PatchFiles::versionOf(stateBytes);
        result       = readSavedState(data, sizeInBytes, restoredTree);
    }

    if (result.wasOk() && openedFile.has_value()) {
        StateProperties openedState(restoredTree);

        openedState.patchFile.setValue(openedFile->getFullPathName(), JuceKit::Edit::untracked);
    }

    {
        const juce::ScopedLock lock(restoreLock);

        loadError = result.getErrorMessage();

        if (result.wasOk()) {
            pendingRestoreState   = restoredTree;
            pendingRestoreVersion = stateVersion;
            refusedState          = {};
        }
    }

    if (result.failed()) {
        return result;
    }

    if (juce::MessageManager::existsAndIsCurrentThread()) {
        applyRestoredState();

        return result;
    }

    juce::WeakReference<SequenceTreeAudioProcessor> safeThis (this);

    juce::MessageManager::callAsync([safeThis]() mutable {
        if (safeThis != nullptr) {
            safeThis->applyRestoredState();
        }
    });

    return result;
}

juce::Result SequenceTreeAudioProcessor::readSavedState(const void* data, int sizeInBytes, juce::ValueTree& restoredTree)
{
    const juce::String unreadable = "The saved state could not be read. It is not a SequenceTree patch, or it is damaged.";

    std::unique_ptr<juce::XmlElement> xmlState = StateJson::read(data, sizeInBytes);

    if (xmlState == nullptr) {
        xmlState = getXmlFromBinary(data, sizeInBytes);
    }

    if (xmlState == nullptr) {
        return juce::Result::fail(unreadable);
    }

    restoredTree = juce::ValueTree::fromXml(*xmlState);

    if (! restoredTree.isValid()) {
        return juce::Result::fail(unreadable);
    }

    const juce::Result accepted = checkRestoredTree(restoredTree);

    const juce::ValueTree restoredParameters = restoredTree.getChildWithName(valueTreeState.state.getType());

    if (accepted.wasOk() && restoredTree.getType() == ValueTreeIdentifiers::PluginState && restoredParameters.isValid()) {
        valueTreeState.replaceState(restoredParameters.createCopy());
    }

    return accepted;
}

juce::Result SequenceTreeAudioProcessor::checkRestoredTree(const juce::ValueTree& restoredTree)
{
    const StateProperties state(restoredTree);

    const int savedSchemaVersion = state.schemaVersion;

    if (savedSchemaVersion > PluginDocument::schemaVersion) {
        return juce::Result::fail("The saved state was made by a newer version of SequenceTree.");
    }

    juce::ValueTree restoredNodeMap = restoredTree;

    if (restoredTree.getType() == ValueTreeIdentifiers::PluginState) {
        restoredNodeMap = restoredTree.getChildWithName(ValueTreeIdentifiers::NodeMap);
    }

    if (restoredNodeMap.getType() != ValueTreeIdentifiers::NodeMap) {
        return juce::Result::fail("This file is not a SequenceTree patch.");
    }

    const juce::String nodeMapProblem = GraphState::findNodeMapProblem(restoredNodeMap);

    if (nodeMapProblem.isNotEmpty()) {
        return juce::Result::fail("The saved state is inconsistent. " + nodeMapProblem);
    }

    return juce::Result::ok();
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
