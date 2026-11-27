#pragma once

#include "Processor/Channels/AudioUIBridge.h"
#include "Core/Traversal/NodeRowMap.h"
#include "FlagScheduler.h"
#include "NoteScheduler.h"
#include <cstdint>
#include <memory>
#include <atomic>

/*
    The part of playback that carries out what a traversal decides. The traversal only works out
    which node comes next; this plays it, scheduling its notes, chords and modulator, firing its
    flags, starting walks on other trees it jumps to, and telling the canvas what to light and move.
    When a note ends it repeats the node, steps the walk on, or removes a traversal a flag marked.
    Scripts call it to step the walk and play notes, and chains of chords and jumps setting each
    other off are limited in depth.

    Each EventManager owns one, on the audio thread.
*/

/* refactor needed for this massive, multi purpose class, decompoisition into smaller single purpose classes needed most likely */

class TraversalDispatcher : public ScriptHost
{
public:

    TraversalDispatcher(NoteScheduler& scheduler, AudioUIBridge& bridge);

    int  advance     (int steps)              noexcept [[clang::nonblocking]] override;
    int  noteDuration(int nodeId)             noexcept [[clang::nonblocking]] override;
    void playNote    (const ScriptNote& note) noexcept [[clang::nonblocking]] override;

    void pushNote         (const GraphSnapshot::Node& node, int runId, const DispatchContext& context, double sample, bool isPrimaryRepeat = false) noexcept [[clang::nonblocking]];
    void handleExpiredNote(const NoteScheduler::ActiveNote& expiredNote, double expiryTime, const DispatchContext& context)            noexcept [[clang::nonblocking]];

    TraversalPool::Instance* prepareTraversal(int runId, int rootId, int startNodeId, const TraversalInfo::Settings& traversal, const DispatchContext& context) noexcept [[clang::nonblocking]];

    FlagScheduler flagScheduler;

private:

    struct NoteDispatch;
    struct NotePlan;

    void applyStepResult(const TraversalLogic::StepResult& step, const GraphSnapshot::NodeMap& nodes, int runId, int typeId);
    void applyTreeJump  (const TraversalLogic::StepResult& step, TraversalLogic& traversal, TraversalRuntime& runtime, const DispatchContext& context);
    void stepTraversal  (TraversalPool::Instance& instance, int runId, const DispatchContext& context, double expiryTime);
    void removeWalk     (const TraversalLogic& traversal, int shownNodeId, int runId, const DispatchContext& context) noexcept [[clang::nonblocking]];

    void dispatchModulator(const GraphSnapshot::Node& node, int runId, const DispatchContext& context, TraversalLogic& traversalLogic, const GraphSnapshot::Node*& modulatorNode,
                           bool isPrimaryRepeat);

    void hideModulatorHighlight(const Walker& walker, int runId, int typeId);
    void scaleByModulator      (NotePlan& plan, TraversalLogic& traversalLogic, const GraphSnapshot::NodeMap& nodes);

    void overrideVoicing       (NotePlan& plan, const GraphSnapshot::Node& node, const TraversalLogic& traversalLogic, const DispatchContext& context,
                                const ScriptNote& scriptNote, ScriptNote::Kind scriptKind);

    NotePlan planNote(const GraphSnapshot::Node& node, int runId, const DispatchContext& context, TraversalLogic& traversalLogic, const ScriptNote& scriptNote,
                      bool isPrimaryRepeat);

    void pushChordNotes(const NoteDispatch& dispatch, const DispatchContext& context, int parentCount, int transpose) noexcept [[clang::nonblocking]];

    void dispatchVisualProgress(const NoteDispatch& dispatch, const NotePlan& plan, const GraphSnapshot::NodeMap& nodes);
    void dispatchPrimaryArrow  (const NoteDispatch& dispatch, const GraphSnapshot::Node& arrowNode, const GraphSnapshot::Node* voicedAlternative, const GraphSnapshot::Node* nextTarget, int danglingIndex);
    void dispatchModulatorArrow(const NoteDispatch& dispatch, const GraphSnapshot::Node* modulatorNode, const GraphSnapshot::Node* nextModulatorTarget, int danglingIndex);
    void dispatchCrossTree     (const NoteDispatch& dispatch, const DispatchContext& context);

    void startCrossTreeTraversal(const GraphSnapshot::Node& targetRootNode, const TraversalInfo::Settings& traversal, double sample, const DispatchContext& context);
    void pushRootNodeConnection (int rootNodeId, const DispatchContext& context, double sample);

    int resolveDuration(const GraphSnapshot::Node& node, const GraphSnapshot::Node* nextTarget, int lastTargetId, const GraphSnapshot::NodeMap& nodes, int danglingIndex);

    bool markChordVisited(int nodeId);

    static void applyBaseVoicing(NoteScheduler::NoteVoicing& voicing, const TraversalInfo::Settings& traversal, const DispatchContext& context, int transpose);

    static double traversalTempoMultiplier(const TraversalLogic& traversalLogic, const DispatchContext& context);

    struct NoteDispatch
    {
        const GraphSnapshot::Node& node;

        TraversalLogic& traversal;

        int runId       = -1;
        int duration    = 0;
        int wallClockMs = 0;
        int typeId      = -1;

        double sample          = 0.0;
        double tempoMultiplier = 1.0;

        BridgeCommands::TrailSource source = BridgeCommands::TrailSource::Live;
    };

    struct NotePlan
    {
        const GraphSnapshot::Node* modulatorNode            = nullptr;
        const GraphSnapshot::Node* nextTarget               = nullptr;
        const GraphSnapshot::Node* nextModulatorTarget      = nullptr;
        const GraphSnapshot::Node* alternativeNode          = nullptr;
        const GraphSnapshot::Node* alternativeModulatorNode = nullptr;

        int duration                 = 0;
        int transpose                = 0;
        int scriptTranspose          = 0;
        int nodeCount                = 1;
        int danglingIndex            = -1;
        int alternativeDanglingIndex = -1;
        int modulatorDanglingIndex   = -1;

        double tempoMultiplier = 1.0;

        NoteScheduler::NoteVoicing voicing;
    };

    struct MainRun
    {
        TraversalPool::Instance* instance = nullptr;

        const DispatchContext* context = nullptr;

        int runId = -1;

        ScriptNote note;
    };

    static constexpr int maxDispatchDepth = 32;

    NoteScheduler& scheduler;
    AudioUIBridge& bridge;

    int dispatchDepth = 0;

    MainRun mainRun;

    NodeRowMap chordVisits;

    std::vector<std::pair<int, int>> chordFrontier;
    std::vector<int>                 crossTreeScratch;
};
