#include <ArsNovaUI/Buttons/IconButton.h>
#include <ArsNovaUI/Canvas/CanvasArrow.h>
#include <ArsNovaUI/Canvas/CanvasController.h>
#include <ArsNovaUI/Canvas/CanvasDocument.h>
#include <ArsNovaUI/Canvas/CanvasHitTester.h>
#include <ArsNovaUI/Canvas/CanvasIdentifiers.h>
#include <ArsNovaUI/Canvas/CanvasNode.h>
#include <ArsNovaUI/Canvas/EditCanvas.h>
#include <ArsNovaUI/Canvas/NodeManager.h>
#include <ArsNovaUI/Theme/CustomLookAndFeel.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <memory>
#include <vector>

import SequenceTree.Core;
import SequenceTree.Processor;
import SequenceTree.Editor;
import SequenceTree.ProcessorTestSupport;
import SequenceTree.EditorTestSupport;

struct DragScene
{
    std::unique_ptr<SequenceTreeAudioProcessor> processor;
    std::unique_ptr<juce::AudioProcessorEditor> openedEditor;

    std::vector<int> treeIds;
    std::vector<int> neighbourIds;
    std::vector<int> backgroundIds;
    std::vector<int> movedIds;
};

struct DragRig
{
    HostedPlayback playback;
    juce::Image    frameImage;
};

struct DragFrameTime
{
    double gesture      = 0.0;
    double graphBuilder = 0.0;
    double audio        = 0.0;
    double canvasUpdate = 0.0;
    double paint        = 0.0;
};

struct DragPhaseTimes
{
    std::vector<double> gesture;
    std::vector<double> graphBuilder;
    std::vector<double> canvasUpdate;
    std::vector<double> paint;
    std::vector<double> stillPaint;
    std::vector<double> messageThread;
    std::vector<double> audio;

    int playedNotes = 0;
};

static constexpr int gridSpacing     = 60;
static constexpr int gridColumns     = 16;
static constexpr int treeBranching   = 3;
static constexpr int modulatorEvery  = 8;
static constexpr int crossRootEvery  = 16;
static constexpr int neighbourNodes  = 32;
static constexpr int backgroundNodes = 64;
static constexpr int treeGap         = 120;
static constexpr int warmupFrames    = 5;
static constexpr int measuredFrames  = 60;
static constexpr int stillFrames     = 20;
static constexpr int framesPerSweep  = 20;
static constexpr int blocksPerFrame  = 2;
static constexpr int warmupBlocks    = 50;
static constexpr int blockSize       = 512;
static constexpr int midiCapacity    = 2048;
static constexpr int editorWidth     = 1500;
static constexpr int editorHeight    = 860;
static constexpr int percentileTop   = 90;
static constexpr int percentileScale = 100;

static constexpr float dragStepPixels = 3.0f;
static constexpr float displayScale   = 2.0f;

static constexpr double sampleRate = 48000.0;
static constexpr double tempo      = 120.0;

static std::vector<int> addGridTree(GraphState& graph, juce::Point<int> origin, int nodeCount)
{
    const std::size_t idCapacity = static_cast<std::size_t>(nodeCount);

    std::vector<int> ids;

    ids.reserve(idCapacity);

    const int rootId = createRoot(graph, origin.x, origin.y);

    ids.push_back(rootId);

    for (int index = 1; index < nodeCount; ++index) {
        const int parentIndex = (index - 1) / treeBranching;
        const int x           = origin.x + index % gridColumns * gridSpacing;
        const int y           = origin.y + index / gridColumns * gridSpacing;
        const int parentId    = ids[static_cast<std::size_t>(parentIndex)];
        const int childId     = createChild(graph, parentId, x, y);

        ids.push_back(childId);
    }

    return ids;
}

static DragScene makeDragScene(int treeNodes)
{
    DragScene scene;

    scene.processor    = makeProcessor(juce::AudioProcessor::wrapperType_VST3);
    scene.openedEditor = std::unique_ptr<juce::AudioProcessorEditor>(scene.processor->createEditor());

    SequenceTreeAudioProcessorEditor& editor = dynamic_cast<SequenceTreeAudioProcessorEditor&>(*scene.openedEditor);

    GraphState& graph = scene.processor->document.graphState;

    editor.setSize(editorWidth, editorHeight);

    const juce::Point<int> treeOrigin       = visibleWorldOrigin(editor.workspace.nodeCanvas);
    const int              treeRows         = treeNodes / gridColumns + 1;
    const int              treeWidth        = gridColumns * gridSpacing;
    const int              treeHeight       = treeRows * gridSpacing;
    const juce::Point<int> neighbourOrigin  = treeOrigin + juce::Point<int>(treeWidth + treeGap, 0);
    const juce::Point<int> backgroundOrigin = treeOrigin + juce::Point<int>(0, treeHeight + treeGap);
    const juce::Point<int> modulatorOffset  = juce::Point<int>(gridSpacing, gridSpacing) / 2;

    scene.treeIds       = addGridTree(graph, treeOrigin, treeNodes);
    scene.neighbourIds  = addGridTree(graph, neighbourOrigin, neighbourNodes);
    scene.backgroundIds = addGridTree(graph, backgroundOrigin, backgroundNodes);
    scene.movedIds      = scene.treeIds;

    scene.movedIds.insert(scene.movedIds.end(), scene.neighbourIds.begin(), scene.neighbourIds.end());

    for (std::size_t index = 0; index < scene.treeIds.size(); index += modulatorEvery) {
        const int                nodeId            = scene.treeIds[index];
        const NodeInfo::Position nodePosition      = graph.getNodePosition(nodeId);
        const juce::Point<int>   modulatorPosition = juce::Point<int>(nodePosition.xPosition, nodePosition.yPosition) + modulatorOffset;

        const juce::ValueTree modulator = NodeFactory(graph, nullptr).create(NodeCreationMode::Modulator, nodeId, false, { modulatorPosition.x, modulatorPosition.y, nodeRadius });

        REQUIRE(modulator.isValid());

        scene.movedIds.push_back(modulator.getProperty(ArsNovaUI::CanvasIdentifiers::Id));
    }

    for (std::size_t index = crossRootEvery - 1; index < scene.treeIds.size(); index += crossRootEvery) {
        editor.workspace.graphDocument.connect(scene.treeIds[index], scene.neighbourIds.front(), ArsNovaUI::CanvasDocument::ConnectionGesture::NodeOntoRoot);
    }

    rebuildAndPublish(*scene.processor);

    editor.workspace.nodeCanvas.handleAsyncUpdate();

    scene.processor->document.undoManager.clearUndoHistory();

    return scene;
}

static juce::MouseEvent dragEventOn(ArsNovaUI::CanvasNode& node, juce::Point<float> canvasCursor, juce::Point<float> canvasPress)
{
    const juce::MouseInputSource source = juce::Desktop::getInstance().getMainMouseSource();

    const juce::ModifierKeys leftButton(juce::ModifierKeys::leftButtonModifier);

    const juce::Time now = juce::Time::getCurrentTime();

    juce::Component* const canvas = node.getParentComponent();

    const juce::Point<float> cursor = node.getLocalPoint(canvas, canvasCursor);
    const juce::Point<float> press  = node.getLocalPoint(canvas, canvasPress);

    return juce::MouseEvent(source, cursor, leftButton, juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                            juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY,
                            &node, &node, now, press, now, 1, true);
}

static double timeEditorPaint(SequenceTreeAudioProcessorEditor& editor, juce::Image& frameImage)
{
    const juce::AffineTransform displayTransform = juce::AffineTransform::scale(displayScale);

    const double paintStart = juce::Time::getMillisecondCounterHiRes();

    editor.lookAndFeel.frostedBackdropStale = true;

    juce::Graphics graphics(frameImage);

    graphics.addTransform(displayTransform);

    editor.paintEntireComponent(graphics, true);

    const double paintEnd = juce::Time::getMillisecondCounterHiRes();

    return paintEnd - paintStart;
}

static DragFrameTime timeDragFrame(SequenceTreeAudioProcessorEditor& editor, DragRig& rig, const juce::MouseEvent& drag)
{
    SequenceTreeAudioProcessor& processor = dynamic_cast<SequenceTreeAudioProcessor&>(editor.processor);

    const double frameStart = juce::Time::getMillisecondCounterHiRes();

    editor.workspace.nodeController.mouseDrag(drag);

    const double gestureEnd = juce::Time::getMillisecondCounterHiRes();

    processor.rtGraphBuilder.handleUpdateNowIfNeeded();

    const double graphBuilderEnd = juce::Time::getMillisecondCounterHiRes();

    rig.playback.play(blocksPerFrame);

    const double audioEnd = juce::Time::getMillisecondCounterHiRes();

    editor.workspace.nodeCanvas.handleAsyncUpdate();

    const double canvasUpdateEnd = juce::Time::getMillisecondCounterHiRes();

    DragFrameTime frameTime;

    frameTime.gesture      = gestureEnd - frameStart;
    frameTime.graphBuilder = graphBuilderEnd - gestureEnd;
    frameTime.audio        = audioEnd - graphBuilderEnd;
    frameTime.canvasUpdate = canvasUpdateEnd - audioEnd;
    frameTime.paint        = timeEditorPaint(editor, rig.frameImage);

    return frameTime;
}

static DragPhaseTimes dragAcrossFrames(DragScene& scene, bool playing)
{
    SequenceTreeAudioProcessor&       processor = *scene.processor;
    SequenceTreeAudioProcessorEditor& editor    = dynamic_cast<SequenceTreeAudioProcessorEditor&>(*scene.openedEditor);

    ArsNovaUI::CanvasNode* const rootNode = editor.workspace.nodeCanvas.nodeManager.find(scene.treeIds.front());

    REQUIRE(rootNode != nullptr);

    const juce::Point<float> pressPoint  = rootNode->getBoundsInParent().getCentre().toFloat();
    const int                imageWidth  = juce::roundToInt(static_cast<float>(editor.getWidth()) * displayScale);
    const int                imageHeight = juce::roundToInt(static_cast<float>(editor.getHeight()) * displayScale);

    DragRig rig { HostedPlayback(processor, sampleRate, blockSize), juce::Image(juce::Image::ARGB, imageWidth, imageHeight, true, juce::NativeImageType()) };

    DragPhaseTimes times;

    float cursorOffset = 0.0f;

    rig.playback.playHead.position.setIsPlaying(playing);
    rig.playback.playHead.position.setBpm(tempo);
    rig.playback.midi.ensureSize(midiCapacity);

    processor.setPlayHead(&rig.playback.playHead);
    processor.prepareToPlay(sampleRate, blockSize);

    rig.playback.play(warmupBlocks);

    editor.workspace.nodeCanvas.handleAsyncUpdate();

    for (int frame = 0; frame < warmupFrames + stillFrames; ++frame) {
        const double stillPaint = timeEditorPaint(editor, rig.frameImage);

        if (frame >= warmupFrames) {
            times.stillPaint.push_back(stillPaint);
        }
    }

    editor.workspace.nodeController.mouseDown(dragEventOn(*rootNode, pressPoint, pressPoint));

    for (int frame = 0; frame < warmupFrames + measuredFrames; ++frame) {
        float step = -dragStepPixels;

        if (frame / framesPerSweep % 2 == 0) {
            step = dragStepPixels;
        }

        cursorOffset += step;

        const juce::Point<float> cursor    = pressPoint + juce::Point<float>(cursorOffset, 0.0f);
        const juce::MouseEvent   drag      = dragEventOn(*rootNode, cursor, pressPoint);
        const DragFrameTime      frameTime = timeDragFrame(editor, rig, drag);
        const double             onMessage = frameTime.gesture + frameTime.graphBuilder + frameTime.canvasUpdate + frameTime.paint;

        if (frame < warmupFrames) {
            continue;
        }

        times.gesture      .push_back(frameTime.gesture);
        times.graphBuilder .push_back(frameTime.graphBuilder);
        times.canvasUpdate .push_back(frameTime.canvasUpdate);
        times.paint        .push_back(frameTime.paint);
        times.messageThread.push_back(onMessage);
        times.audio        .push_back(frameTime.audio);
    }

    const juce::Point<float> releasePoint = pressPoint + juce::Point<float>(cursorOffset, 0.0f);

    editor.workspace.nodeController.mouseUp(dragEventOn(*rootNode, releasePoint, pressPoint));

    processor.releaseResources();
    processor.setPlayHead(nullptr);

    times.playedNotes = rig.playback.noteOns;

    return times;
}

static void printPhase(const char* phase, std::vector<double> times, int draggedNodes, const char* playbackText)
{
    if (times.empty()) {
        return;
    }

    std::ranges::sort(times);

    const std::size_t medianIndex     = times.size() / 2;
    const std::size_t percentileIndex = times.size() * percentileTop / percentileScale;

    const double median     = times[medianIndex];
    const double percentile = times[percentileIndex];
    const double largest    = times.back();

    std::printf("drag\t%d\t%s\t%s\t%.3f\t%.3f\t%.3f\n", draggedNodes, playbackText, phase, median, percentile, largest);
}

TEST_CASE("dragging a root moves its whole tree, timed by phase per frame", "[.benchmark][drag]")
{
    const int  treeNodes = GENERATE(16, 64, 256);
    const bool playing   = GENERATE(false, true);

    DragScene scene = makeDragScene(treeNodes);

    GraphState& graph = scene.processor->document.graphState;

    std::vector<NodeInfo::Position> startPositions;

    for (const int nodeId : scene.movedIds) {
        startPositions.push_back(graph.getNodePosition(nodeId));
    }

    const NodeInfo::Position backgroundStart = graph.getNodePosition(scene.backgroundIds.front());

    const DragPhaseTimes times = dragAcrossFrames(scene, playing);

    const NodeInfo::Position rootEnd       = graph.getNodePosition(scene.treeIds.front());
    const NodeInfo::Position backgroundEnd = graph.getNodePosition(scene.backgroundIds.front());

    const int rootDeltaX   = rootEnd.xPosition - startPositions.front().xPosition;
    const int rootDeltaY   = rootEnd.yPosition - startPositions.front().yPosition;
    const int draggedNodes = static_cast<int>(scene.movedIds.size());
    const int graphNodes   = graph.nodeMap.getNumChildren();

    int movedWithRoot = 0;

    for (std::size_t index = 0; index < scene.movedIds.size(); ++index) {
        const NodeInfo::Position endPosition = graph.getNodePosition(scene.movedIds[index]);

        const int deltaX = endPosition.xPosition - startPositions[index].xPosition;
        const int deltaY = endPosition.yPosition - startPositions[index].yPosition;

        if (deltaX == rootDeltaX && deltaY == rootDeltaY) {
            ++movedWithRoot;
        }
    }

    const char* playbackText = "stopped";

    if (playing) {
        playbackText = "playing";
    }

    std::printf("drag\t%d\t%s\tgraphNodes\t%d\tplayedNotes\t%d\n", draggedNodes, playbackText, graphNodes, times.playedNotes);

    printPhase("gesture",       times.gesture,       draggedNodes, playbackText);
    printPhase("graphBuilder",  times.graphBuilder,  draggedNodes, playbackText);
    printPhase("canvasUpdate",  times.canvasUpdate,  draggedNodes, playbackText);
    printPhase("paint",         times.paint,         draggedNodes, playbackText);
    printPhase("stillPaint",    times.stillPaint,    draggedNodes, playbackText);
    printPhase("messageThread", times.messageThread, draggedNodes, playbackText);
    printPhase("audio",         times.audio,         draggedNodes, playbackText);

    CHECK(rootDeltaX != 0);
    CHECK(movedWithRoot == draggedNodes);
    CHECK(backgroundEnd.xPosition == backgroundStart.xPosition);
}
