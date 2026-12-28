module SequenceTree.Processor;

import "JuceKit/JuceProcessor.h";
import "JuceKit/TrustedNonblocking.h";

NotePlan::NotePlan(const GraphSnapshot::Node& node, const DispatchContext& context, TraversalPool::Instance& instance,
                   const TraversalLogic::ModulatorStep& modulatorStep) noexcept [[clang::nonblocking]]
    : modulator(modulatorStep)
{
    TraversalLogic& traversalLogic = instance.logic;

    const GraphSnapshot::NodeMap& nodes     = context.nodes;
    const NodeStateTable&         nodeState = traversalLogic.childSelector.nodeState;

    ScriptNote scriptNote;

    if (instance.runtime.scriptNote.nodeId == node.nodeID) {
        scriptNote = instance.runtime.scriptNote;
    }

    if (scriptNote.kind == ScriptNote::Kind::Silent) {
        voicing.sound = NoteScheduler::Sound::Silent;
    }

    TRUSTED_NONBLOCKING(jassert(context.sampleRate > 0.0));

    alternativeNode = TraversalRule::voicedAlternative(nodes, nodeState, node.nodeID);
    nextTarget      = traversalLogic.peekNextTarget(nodes);
    tempoMultiplier = traversalTempoMultiplier(traversalLogic, context);
    nodeCount       = nodeState.get(NodeStateSlot::Count, node.nodeID) + 1;
    transpose       = traversalLogic.traversal.transpose;

    overrideVoicing(node, scriptNote);

    resolveTiming(node, nodes, traversalLogic, scriptNote);

    applyBaseVoicing(voicing, traversalLogic.traversal, context, transpose);
}

NotePlan::ArrowTiming NotePlan::resolveDuration(const GraphSnapshot::Node& node, const GraphSnapshot::Node* nextTarget, std::optional<NodeInfo::Id> lastTargetId,
                                                const GraphSnapshot::NodeMap& nodes, std::optional<std::size_t> danglingIndex) noexcept [[clang::nonblocking]]
{
    ArrowTiming timing;

    if (!node.notes.empty() && node.notes[0].duration > 0) {
        timing.duration = node.notes[0].duration;
    }

    if (nextTarget != nullptr) {
        const std::optional<ArrowTiming> connectionTiming = timingToNext(node, nextTarget);

        if (connectionTiming.has_value() && connectionTiming->duration > 0) {
            timing = *connectionTiming;
        }
    }
    else if (NodeInfo::kindTraits[node.nodeType].isAlternative) {
        if (node.alternativeArrowDuration.has_value() && *node.alternativeArrowDuration > 0) {
            timing = { *node.alternativeArrowDuration, node.alternativeArrowDurationRatio };
        }
    }
    else {
        ArrowTiming danglingTiming { .duration = 0 };

        if (danglingIndex.has_value() && *danglingIndex < node.danglingArrows.size()) {
            const GraphSnapshot::Node::DanglingArrow& dangling = node.danglingArrows[*danglingIndex];

            danglingTiming = { dangling.duration, dangling.durationRatio };
        }

        if (danglingTiming.duration > 0) {
            timing = danglingTiming;
        }
        else {
            const GraphSnapshot::Node* parentNode = nodes.find(lastTargetId);

            if (parentNode != nullptr) {
                const GraphSnapshot::Connection* const connection = parentNode->findConnection(node.nodeID);

                if (connection != nullptr && connection->duration.has_value() && *connection->duration > 0) {
                    timing = { *connection->duration, connection->durationRatio };
                }
            }
        }
    }

    return timing;
}

void NotePlan::applyBaseVoicing(NoteScheduler::NoteVoicing& voicing, const TraversalInfo::Settings& traversal, const DispatchContext& context, int transpose) noexcept [[clang::nonblocking]]
{
    const int totalTranspose    = transpose + context.transpose;
    const double scaledVelocity = traversal.velocityMultiplier * context.velocityScale;

    voicing.channel            = traversal.channel;
    voicing.transpose          = totalTranspose;
    voicing.velocityMultiplier = scaledVelocity;
}

void NotePlan::overrideVoicing(const GraphSnapshot::Node& node, const ScriptNote& scriptNote)
{
    if (alternativeNode != nullptr && ! alternativeNode->notes.empty()) {
        voicing.pitchOverride    = alternativeNode->notes[0].pitch;
        voicing.velocityOverride = alternativeNode->notes[0].velocity;
    }

    if (scriptNote.kind == ScriptNote::Kind::Played) {
        int voicedPitch = GraphSnapshot::Note::fallbackValue;

        if (!node.notes.empty()) {
            voicedPitch = node.notes[0].pitch;
        }

        if (voicing.pitchOverride.has_value()) {
            voicedPitch = *voicing.pitchOverride;
        }

        voicing.pitchOverride    = std::clamp(scriptNote.pitch, NodeInfo::minimumMidiPitch, NodeInfo::maximumMidiPitch);
        voicing.velocityOverride = std::clamp(scriptNote.velocity, NodeInfo::silentMidiVelocity, NodeInfo::maximumMidiVelocity);
        scriptTranspose          = *voicing.pitchOverride - voicedPitch;
    }
}

void NotePlan::resolveTiming(const GraphSnapshot::Node& node, const GraphSnapshot::NodeMap& nodes, const TraversalLogic& traversalLogic, const ScriptNote& scriptNote)
{
    const NodeStateTable& nodeState = traversalLogic.childSelector.nodeState;

    const TraversalInfo::Key activeKey = traversalLogic.traversal.key;

    const std::optional<NodeInfo::Id> lastTargetId = traversalLogic.primary.last;

    ArrowTiming arrowTiming;

    const auto danglingArrowFor = [&nodeState, activeKey](const GraphSnapshot::Node& target) {
        const int count = nodeState.get(NodeStateSlot::Count, target.nodeID) + 1;

        return TraversalRule::selectDanglingArrow(target, count, activeKey);
    };

    danglingIndex = danglingArrowFor(node);

    if (alternativeNode != nullptr) {
        alternativeDanglingIndex = danglingArrowFor(*alternativeNode);
        arrowTiming              = resolveDuration(*alternativeNode, nextTarget, lastTargetId, nodes, alternativeDanglingIndex);
    }
    else {
        arrowTiming = resolveDuration(node, nextTarget, lastTargetId, nodes, danglingIndex);
    }

    duration = arrowTiming.duration;

    if (scriptNote.kind == ScriptNote::Kind::Played) {
        duration = std::clamp(scriptNote.duration, 1.0, NodeInfo::maximumDurationMs);
    }

    if (modulator.current != nullptr) {
        scaleByModulator(traversalLogic, nodes);
    }

    const double soundingLength    = duration * arrowTiming.durationRatio;
    const double wallClockDuration = duration / tempoMultiplier;
    const double boundedWallClock  = std::clamp(wallClockDuration, 0.0, NodeInfo::maximumDurationMs);

    soundingDuration = std::clamp(soundingLength, 0.0, NodeInfo::maximumDurationMs);
    wallClockMs      = static_cast<int>(boundedWallClock);
}

void NotePlan::scaleByModulator(const TraversalLogic& traversalLogic, const GraphSnapshot::NodeMap& nodes)
{
    const GraphSnapshot::Node* modulatorValueNode = modulator.current;

    if (modulator.alternative != nullptr) {
        modulatorValueNode = modulator.alternative;
    }

    const double modulatorDuration = resolveDuration(*modulatorValueNode, modulator.next, traversalLogic.mod.walker.last, nodes, modulator.danglingIndex).duration;

    const double modulatorScale = modulatorDuration / NodeInfo::millisecondsPerSecond;
    const double scaledDuration = duration * modulatorScale;

    duration   = std::clamp(scaledDuration, 0.0, NodeInfo::maximumDurationMs);
    transpose += modulatorValueNode->modulatorPitchOffset;
}

double NotePlan::traversalTempoMultiplier(const TraversalLogic& traversalLogic, const DispatchContext& context)
{
    const GraphSnapshot::Node* const rootNode = context.nodes.find(traversalLogic.rootId);

    double traversalMultiplier = traversalLogic.traversal.tempoMultiplier;

    if (rootNode != nullptr) {
        for (const TraversalInfo::Settings& rootTraversal : rootNode->traversals) {
            if (rootTraversal.key == traversalLogic.traversal.key) {
                traversalMultiplier = rootTraversal.tempoMultiplier;

                break;
            }
        }
    }

    if (traversalMultiplier <= 0.0) {
        traversalMultiplier = 1.0;
    }

    const double combinedMultiplier = context.tempoMultiplier * traversalMultiplier;

    return std::clamp(combinedMultiplier, TraversalInfo::Settings::minimumTempoMultiplier, TraversalInfo::Settings::maximumTempoMultiplier);
}

std::optional<NotePlan::ArrowTiming> NotePlan::timingToNext(const GraphSnapshot::Node& node, const GraphSnapshot::Node* nextTarget) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::Connection* const connection = node.findConnection(nextTarget->nodeID);

    if (NodeInfo::kindTraits[node.nodeType].isAlternative) {
        if (! node.alternativeArrowDuration.has_value()) {
            return std::nullopt;
        }

        return ArrowTiming { *node.alternativeArrowDuration, node.alternativeArrowDurationRatio };
    }

    if (nextTarget->nodeType == NodeInfo::Kind::TraversalFlag || connection == nullptr || ! connection->duration.has_value()) {
        return std::nullopt;
    }

    return ArrowTiming { *connection->duration, connection->durationRatio };
}
