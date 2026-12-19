#include <catch2/catch_test_macros.hpp>
#include <juce_graphics/juce_graphics.h>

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

    processor.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.recentPatches.listFile = listFile.getFile();

    processor.getStateInformation(savedState);

    CHECK(! patchFile.getFile().existsAsFile());

    REQUIRE(processor.savePatchFile());

    CHECK(patchFile.getFile().existsAsFile());
    CHECK(processor.document.recentPatches.files() == listedFiles);
}

TEST_CASE("a new patch keeps the name Untitled when the document's own unsaved Untitled is the only claim on it", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;

    TemporaryFolder temporary;

    processor.document.patchFolder = temporary.folder;

    const juce::File first  = processor.document.claimUntitledPatch();
    const juce::File second = processor.document.claimUntitledPatch();

    CHECK(first.getFileNameWithoutExtension() == "Untitled");
    CHECK(second == first);
}

TEST_CASE("the plugin state never writes the patch file, only saving the open patch does", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };
    juce::TemporaryFile listFile  { ".txt" };

    processor.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.recentPatches.listFile = listFile.getFile();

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

    processor.document.recentPatches.listFile = listFile.getFile();

    createRoot(processor.document.graphState, 0, 0);

    const std::optional<juce::MemoryBlock> neverSaved = SequenceTreeAudioProcessor::lastSavedState(processor);

    REQUIRE(neverSaved.has_value());
    CHECK(neverSaved->isEmpty());

    processor.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    REQUIRE(processor.savePatchFile());

    createRoot(processor.document.graphState, 100, 100);

    const std::optional<juce::MemoryBlock> state = SequenceTreeAudioProcessor::lastSavedState(processor);

    REQUIRE(state.has_value());
    REQUIRE_FALSE(state->isEmpty());

    relaunched.setStateInformation(state->getData(), static_cast<int>(state->getSize()));

    CHECK(relaunched.document.graphState.nodeMap.getNumChildren() == 1);
}

TEST_CASE("the open patch has unsaved changes after an edit until it is saved or a state is restored", "[graph][patch]")
{
    SequenceTreeAudioProcessor processor;

    juce::MemoryBlock savedState;

    juce::TemporaryFile patchFile { StateJson::patchExtension };
    juce::TemporaryFile listFile  { ".txt" };

    processor.document.patch.setProperty(ValueTreeIdentifiers::PatchFile, patchFile.getFile().getFullPathName(), nullptr);

    processor.document.recentPatches.listFile = listFile.getFile();

    CHECK_FALSE(processor.document.unsavedChanges.hasChanges.load());

    createRoot(processor.document.graphState, 0, 0);

    CHECK(processor.document.unsavedChanges.hasChanges.load());

    REQUIRE(processor.savePatchFile());

    CHECK_FALSE(processor.document.unsavedChanges.hasChanges.load());

    createRoot(processor.document.graphState, 100, 100);

    processor.getStateInformation(savedState);

    CHECK(processor.document.unsavedChanges.hasChanges.load());

    const int savedSize = static_cast<int>(savedState.getSize());

    processor.setStateInformation(savedState.getData(), savedSize);

    CHECK_FALSE(processor.document.unsavedChanges.hasChanges.load());
}

TEST_CASE("recent patches list the recorded patch files newest first, without missing files, up to the limit", "[graph][patch]")
{
    const juce::File temporaryFolder = juce::File::getSpecialLocation(juce::File::tempDirectory);
    const juce::File folder          = temporaryFolder.getNonexistentChildFile("RecentPatches", "", false);

    RecentPatches recentPatches;

    juce::Array<juce::File> patchFiles;

    folder.createDirectory();

    recentPatches.listFile = folder.getChildFile("Recent Patches.txt");

    for (int index = 0; index <= RecentPatches::maximumPatchCount; ++index) {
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
