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

    REQUIRE(processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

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
    CHECK(processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);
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

    REQUIRE(processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

    createRoot(processor.document.graphState, 100, 100);

    const std::optional<juce::MemoryBlock> state = SequenceTreeAudioProcessor::lastSavedState(processor);

    REQUIRE(state.has_value());
    REQUIRE_FALSE(state->isEmpty());

    const int stateSize = static_cast<int>(state->getSize());

    relaunched.setStateInformation(state->getData(), stateSize);

    CHECK(relaunched.document.graphState.nodeMap.getNumChildren() == 1);
}

TEST_CASE("the open patch has unsaved changes after an edit until it is saved, and a restored state edited after that save still has them", "[graph][patch]")
{
    JuceKit::TemporaryFolder temporary;

    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock savedState;

    const juce::File patchFile = temporary.folder.getChildFile("Song").withFileExtension(StateJson::patchExtension);

    processor.document.patchFiles.patchFolder            = temporary.folder;
    processor.document.patchFiles.recentPatches.listFile = temporary.folder.getChildFile("Recent Patches.txt");

    processor.document.patchFiles.setCurrentFile(patchFile);

    CHECK_FALSE(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    createRoot(processor.document.graphState, 0, 0);

    CHECK(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    REQUIRE(processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);

    CHECK_FALSE(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    createRoot(processor.document.graphState, 100, 100);

    processor.getStateInformation(savedState);

    CHECK(processor.document.patchFiles.unsavedChanges.hasChanges.load());

    const int savedSize = static_cast<int>(savedState.getSize());

    processor.setStateInformation(savedState.getData(), savedSize);

    CHECK(processor.document.patchFiles.unsavedChanges.hasChanges.load());
}

TEST_CASE("songs that remember one never-written patch file are stopped before one replaces another's save", "[graph][patch]")
{
    constexpr int songCount  = 3;
    constexpr int editOffset = 300;

    JuceKit::TemporaryFolder temporary;

    SequenceTreeAudioProcessor reader;

    const juce::File sharedFile = temporary.folder.getChildFile(JuceKit::PatchFiles::untitledName).withFileExtension(StateJson::patchExtension);
    const juce::File listFile   = temporary.folder.getChildFile("Recent Patches.txt");

    const std::vector<JuceKit::PatchFiles::WriteResult> firstSaveOnly { JuceKit::PatchFiles::WriteResult::Written, JuceKit::PatchFiles::WriteResult::ChangedOnDisk, JuceKit::PatchFiles::WriteResult::ChangedOnDisk };

    std::vector<JuceKit::PatchFiles::WriteResult> results;

    std::vector<juce::MemoryBlock> songs(songCount);

    juce::MemoryBlock fileBytes;

    for (int songIndex = 0; songIndex < songCount; ++songIndex) {
        SequenceTreeAudioProcessor song;

        song.document.patchFiles.patchFolder = temporary.folder;

        song.document.patchFiles.setCurrentFile(sharedFile);

        for (int rootIndex = 0; rootIndex <= songIndex; ++rootIndex) {
            createRoot(song.document.graphState, rootIndex, 0);
        }

        song.getStateInformation(songs[songIndex]);
    }

    for (const juce::MemoryBlock& song : songs) {
        SequenceTreeAudioProcessor reopened;

        const int songSize = static_cast<int>(song.getSize());

        reopened.document.patchFiles.patchFolder            = temporary.folder;
        reopened.document.patchFiles.recentPatches.listFile = listFile;

        reopened.setStateInformation(song.getData(), songSize);

        createRoot(reopened.document.graphState, editOffset, editOffset);

        results.push_back(reopened.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion));
    }

    REQUIRE(sharedFile.loadFileAsData(fileBytes));
    REQUIRE(reader.loadPatchData(fileBytes, sharedFile).isEmpty());

    CHECK(results == firstSaveOnly);
    CHECK(reader.document.graphState.nodeMap.getNumChildren() == 2);
}

TEST_CASE("opening a copy of a patch leaves a rule edit waiting in the original's workspace with the original", "[graph][patch]")
{
    JuceKit::TemporaryFolder temporary;

    SequenceTreeAudioProcessor processor;

    PluginDocument& document = processor.document;

    const juce::File listFile     = temporary.folder.getChildFile("Recent Patches.txt");
    const juce::File originalFile = temporary.folder.getChildFile("Song").withFileExtension(StateJson::patchExtension);
    const juce::File copiedFile   = temporary.folder.getChildFile("Song copy").withFileExtension(StateJson::patchExtension);

    const juce::String waitingSource = "local Walk = {} function Walk.main(self) advance(2) end return Walk";
    const juce::String savedSource   = document.traversalRuleState.activeRuleSource();

    juce::MemoryBlock copiedBytes;

    document.patchFiles.patchFolder            = temporary.folder;
    document.patchFiles.recentPatches.listFile = listFile;

    document.patchFiles.setCurrentFile(originalFile);

    REQUIRE(processor.savePatchFile(JuceKit::PatchFiles::Replacing::AnyVersion) == JuceKit::PatchFiles::WriteResult::Written);
    REQUIRE(originalFile.copyFileTo(copiedFile));
    REQUIRE(copiedFile.loadFileAsData(copiedBytes));

    document.workspaceSync.open();

    const juce::File originalWorkspace = document.workspaceSync.directory;
    const juce::File waitingFile       = originalWorkspace.getChildFile(document.workspaceSync.relativePathOf(document.traversalRuleState.activeRuleId));

    REQUIRE(waitingFile.replaceWithText(waitingSource));
    REQUIRE(processor.loadPatchData(copiedBytes, copiedFile).isEmpty());

    document.patchFiles.adopt(copiedFile, copiedBytes);

    CHECK(document.traversalRuleState.activeRuleSource() == savedSource);
    CHECK(waitingFile.loadFileAsString() == waitingSource);
    CHECK(document.workspaceSync.directory != originalWorkspace);
}

TEST_CASE("a state that is the patch file's own bytes restores as saved, and its next save is not questioned", "[graph][patch]")
{
    JuceKit::TemporaryFolder temporary;

    SequenceTreeAudioProcessor relaunched;

    const juce::File patchFile = temporary.folder.getChildFile("Song").withFileExtension(StateJson::patchExtension);
    const juce::File listFile  = temporary.folder.getChildFile("Recent Patches.txt");

    juce::MemoryBlock fileBytes;

    {
        SequenceTreeAudioProcessor processor;

        processor.document.patchFiles.patchFolder            = temporary.folder;
        processor.document.patchFiles.recentPatches.listFile = listFile;

        processor.document.patchFiles.setCurrentFile(patchFile);

        createRoot(processor.document.graphState, 0, 0);

        REQUIRE(processor.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);
    }

    REQUIRE(patchFile.loadFileAsData(fileBytes));

    const int fileSize = static_cast<int>(fileBytes.getSize());

    relaunched.document.patchFiles.patchFolder            = temporary.folder;
    relaunched.document.patchFiles.recentPatches.listFile = listFile;

    relaunched.setStateInformation(fileBytes.getData(), fileSize);

    CHECK_FALSE(relaunched.document.patchFiles.unsavedChanges.hasChanges.load());

    createRoot(relaunched.document.graphState, 100, 100);

    CHECK(relaunched.savePatchFile(JuceKit::PatchFiles::Replacing::KnownVersion) == JuceKit::PatchFiles::WriteResult::Written);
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
