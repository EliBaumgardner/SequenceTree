import "JuceKit/JuceProcessor.h";
import "JuceKit/Catch2.h";
import JuceKit.Core;
import JuceKit.Core;
import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;
import std;

TEST_CASE("saving the open patch writes an empty patch to its file and lists it in the recent patches", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };
    juce::TemporaryFile listFile  { ".txt" };

    const juce::Array<juce::File> listedFiles { patchFile.getFile() };

    processor.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.patchFiles.recentPatches.listFile = listFile.getFile();

    processor.getStateInformation(savedState);

    CHECK(! patchFile.getFile().existsAsFile());

    REQUIRE(processor.savePatchFile());

    CHECK(patchFile.getFile().existsAsFile());
    CHECK(processor.document.patchFiles.recentPatches.files() == listedFiles);
}

TEST_CASE("a new patch keeps the name Untitled when the document's own unsaved Untitled is the only claim on it", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;

    JuceKit::TemporaryFolder temporary;

    processor.document.patchFiles.patchFolder = temporary.folder;

    const juce::File first  = processor.document.patchFiles.claimUntitledPatch();
    const juce::File second = processor.document.patchFiles.claimUntitledPatch();

    CHECK(first.getFileNameWithoutExtension() == "Untitled");
    CHECK(second == first);
}

TEST_CASE("a patch file one instance holds is open elsewhere for every other instance until that instance closes", "[graph][patch]")
{
    JuceKit::TemporaryFolder temporary;

    SequenceTreeAudioProcessor processor;

    auto other = std::make_unique<SequenceTreeAudioProcessor>();

    processor.document.patchFiles.patchFolder = temporary.folder;
    other->document.patchFiles.patchFolder    = temporary.folder;

    const juce::File held = other->document.patchFiles.claimUntitledPatch();

    CHECK(processor.document.patchFiles.isOpenElsewhere(held));
    CHECK_FALSE(other->document.patchFiles.isOpenElsewhere(held));
    CHECK(processor.document.patchFiles.claimUntitledPatch() != held);

    other.reset();

    CHECK_FALSE(processor.document.patchFiles.isOpenElsewhere(held));
}

TEST_CASE("the plugin state never writes the patch file, only saving the open patch does", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };
    juce::TemporaryFile listFile  { ".txt" };

    processor.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.patchFiles.recentPatches.listFile = listFile.getFile();

    createRoot(processor.document.graphState, 0, 0);

    processor.getStateInformation(savedState);

    CHECK(! patchFile.getFile().existsAsFile());
    CHECK(processor.savePatchFile());
    CHECK(patchFile.getFile().existsAsFile());
}

TEST_CASE("the last saved state leaves out unsaved edits, and is empty for a patch never saved", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor relaunched;

    juce::TemporaryFile patchFile { StateJson::patchExtension };
    juce::TemporaryFile listFile  { ".txt" };

    processor.document.patchFiles.recentPatches.listFile = listFile.getFile();

    createRoot(processor.document.graphState, 0, 0);

    const std::optional<juce::MemoryBlock> neverSaved = SequenceTreeAudioProcessor::lastSavedState(processor);

    REQUIRE(neverSaved.has_value());
    CHECK(neverSaved->isEmpty());

    processor.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    REQUIRE(processor.savePatchFile());

    createRoot(processor.document.graphState, 100, 100);

    const std::optional<juce::MemoryBlock> state = SequenceTreeAudioProcessor::lastSavedState(processor);

    REQUIRE(state.has_value());
    REQUIRE_FALSE(state->isEmpty());

    const int stateSize = static_cast<int>(state->getSize());

    relaunched.setStateInformation(state->getData(), stateSize);

    CHECK(relaunched.document.graphState.nodeMap.getNumChildren() == 1);
}

TEST_CASE("the open patch has unsaved changes after an edit until it is saved or a state is restored", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };
    juce::TemporaryFile listFile  { ".txt" };

    processor.document.patchFiles.patch.setProperty(JuceKit::PatchIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.patchFiles.recentPatches.listFile = listFile.getFile();

    CHECK_FALSE(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    createRoot(processor.document.graphState, 0, 0);

    CHECK(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    REQUIRE(processor.savePatchFile());

    CHECK_FALSE(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    createRoot(processor.document.graphState, 100, 100);

    processor.getStateInformation(savedState);

    CHECK(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    const int savedSize = static_cast<int>(savedState.getSize());

    processor.setStateInformation(savedState.getData(), savedSize);

    CHECK_FALSE(processor.document.patchFiles.unsavedChanges.hasChanges.load());
}

TEST_CASE("changing the tempo or the host sync marks the patch unsaved, and loading a patch with its own tempo does not", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;
    SequenceTreeAudioProcessor reopened;

    juce::MemoryBlock savedState;

    const char* const changedId = GENERATE(SequenceTreeAudioProcessor::tempoParameterId, SequenceTreeAudioProcessor::hostSyncParameterId);

    juce::AudioProcessorParameter& parameter = *processor.valueTreeState.getParameter(changedId);

    CHECK_FALSE(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    parameter.setValueNotifyingHost(0.37f);

    processor.getStateInformation(savedState);

    CHECK(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    const int savedSize = static_cast<int>(savedState.getSize());

    reopened.setStateInformation(savedState.getData(), savedSize);
    reopened.valueTreeState.copyState();

    CHECK_FALSE(reopened.document.patchFiles.unsavedChanges.hasChanges.load());
}

TEST_CASE("recent patches list the recorded patch files newest first, without missing files, up to the limit", "[graph][patch]")
{
    const juce::File temporaryFolder = juce::File::getSpecialLocation(juce::File::tempDirectory);
    const juce::File folder          = temporaryFolder.getNonexistentChildFile("RecentPatches", "", false);

    JuceKit::RecentPatches recentPatches;

    juce::Array<juce::File> patchFiles;

    folder.createDirectory();

    recentPatches.listFile = folder.getChildFile("Recent Patches.txt");

    for (int index = 0; index <= JuceKit::RecentPatches::maximumPatchCount; ++index) {
        const juce::String patchName = "Patch " + juce::String(index);

        const juce::File patchFile = folder.getChildFile(patchName).withFileExtension(StateJson::patchExtension);

        patchFile.create();

        patchFiles.add(patchFile);

        recentPatches.record(patchFile);
    }

    const juce::Array<juce::File> newestFirst    { patchFiles[6], patchFiles[5], patchFiles[4], patchFiles[3], patchFiles[2], patchFiles[1] };
    const juce::Array<juce::File> reopenedFirst  { patchFiles[3], patchFiles[6], patchFiles[5], patchFiles[4], patchFiles[2], patchFiles[1] };
    const juce::Array<juce::File> withoutDeleted { patchFiles[3], patchFiles[6], patchFiles[4], patchFiles[2], patchFiles[1] };

    CHECK(recentPatches.files() == newestFirst);

    recentPatches.record(patchFiles[3]);

    CHECK(recentPatches.files() == reopenedFirst);

    patchFiles[5].deleteFile();

    CHECK(recentPatches.files() == withoutDeleted);

    folder.deleteRecursively();
}

TEST_CASE("recording the patch already first in the recent patches leaves the list file as it was written", "[graph][patch]")
{
    JuceKit::TemporaryFolder temporary;

    JuceKit::RecentPatches recentPatches;

    const juce::File firstPatch  = temporary.folder.getChildFile("First").withFileExtension(StateJson::patchExtension);
    const juce::File secondPatch = temporary.folder.getChildFile("Second").withFileExtension(StateJson::patchExtension);

    const juce::Time writtenEarlier(2020, 0, 1, 12, 0);

    recentPatches.listFile = temporary.folder.getChildFile("Recent Patches.txt");

    firstPatch .create();
    secondPatch.create();

    recentPatches.record(firstPatch);
    recentPatches.record(secondPatch);

    recentPatches.listFile.setLastModificationTime(writtenEarlier);

    recentPatches.record(secondPatch);

    CHECK(recentPatches.listFile.getLastModificationTime() == writtenEarlier);
}
