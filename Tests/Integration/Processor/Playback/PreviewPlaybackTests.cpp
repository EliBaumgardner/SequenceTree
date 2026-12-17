#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstddef>
#include <vector>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.ProcessorTestSupport;

static std::vector<PlayedNote> playChainWithPreviewTool(float hostSync, int toolFromBlock, int toolUntilBlock)
{
    SequenceTreeAudioProcessor processor;

    addPlayedChain(processor);

    processor.hostSyncParameter.store(hostSync);

    processor.setNonRealtime(true);

    return playProcessor(processor, toolFromBlock, toolUntilBlock);
}

static std::vector<PlayedNote> notesFrom(const std::vector<PlayedNote>& notes, int firstSample, int endSample, int shiftSamples)
{
    std::vector<PlayedNote> found;

    for (PlayedNote note : notes) {
        if (note.sample < firstSample || note.sample >= endSample) {
            continue;
        }

        note.sample += shiftSamples;

        found.push_back(note);
    }

    return found;
}

TEST_CASE("the note preview tool pauses the live walk, and a plugin not synced to the host resumes it where it paused", "[graph][playback][preview]")
{
    constexpr int toolFromBlock  = 100;
    constexpr int toolUntilBlock = 160;
    constexpr int toolFrom       = toolFromBlock * playedBlockSize;
    constexpr int toolUntil      = toolUntilBlock * playedBlockSize;
    constexpr int pause          = toolUntil - toolFrom;
    constexpr int end            = playedBlockCount * playedBlockSize;

    const std::vector<PlayedNote> uninterrupted = playChainWithPreviewTool(0.0f, 0, 0);
    const std::vector<PlayedNote> paused        = playChainWithPreviewTool(0.0f, toolFromBlock, toolUntilBlock);
    const std::vector<PlayedNote> expectedAfter = notesFrom(uninterrupted, toolFrom + 1, end - pause, pause);

    REQUIRE(expectedAfter.size() > 2);

    CHECK(notesFrom(paused, toolFrom, toolUntil, 0).empty());
    CHECK(notesFrom(paused, toolUntil + 1, end, 0) == expectedAfter);
}

TEST_CASE("the note preview tool pauses the live walk, and a plugin synced to the host resumes it at the host's position", "[graph][playback][preview]")
{
    constexpr int toolFromBlock  = 100;
    constexpr int toolUntilBlock = 160;
    constexpr int toolFrom       = toolFromBlock * playedBlockSize;
    constexpr int toolUntil      = toolUntilBlock * playedBlockSize;
    constexpr int end            = playedBlockCount * playedBlockSize;

    const std::vector<PlayedNote> uninterrupted = playChainWithPreviewTool(1.0f, 0, 0);
    const std::vector<PlayedNote> paused        = playChainWithPreviewTool(1.0f, toolFromBlock, toolUntilBlock);
    const std::vector<PlayedNote> beforeResume  = notesFrom(uninterrupted, 0, toolUntil, 0);

    std::vector<PlayedNote> expectedAfter = notesFrom(uninterrupted, toolUntil, end, 0);

    REQUIRE_FALSE(beforeResume.empty());
    REQUIRE(expectedAfter.size() > 2);
    REQUIRE(expectedAfter.front().sample > toolUntil);

    PlayedNote resumed = beforeResume.back();

    resumed.sample = toolUntil;

    expectedAfter.insert(expectedAfter.begin(), resumed);

    CHECK(notesFrom(paused, toolFrom, toolUntil, 0).empty());
    CHECK(notesFrom(paused, toolUntil, end, 0) == expectedAfter);
}
