module;

#include "Libraries/JuceMacros.h"

#include <cstddef>
#include <vector>

module SequenceTree.Processor;

import SequenceTree.Core;
import SequenceTree.Libraries;

NotePlan::NotePlan(const GraphSnapshot::Node& node, const DispatchContext& context, TraversalLogic& traversalLogic, const ScriptNote& scriptNote) noexcept [[clang::nonblocking]]
{
    const GraphSnapshot::NodeMap& nodes = context.nodes;
    const ModulatorWalk&          mod   = traversalLogic.mod;

    const TraversalInfo::Key activeKey = traversalLogic.traversal.key;

    ScriptNote::Kind scriptKind = ScriptNote::Kind::Default;

    ArrowTiming arrowTiming;

    auto danglingArrowFor = [&](const GraphSnapshot::Node& target) {
        const int count = traversalLogic.childSelector.nodeState.get(NodeStateSlot::Count, target.nodeID) + 1;

        return TraversalRule::selectDanglingArrow(target, count, activeKey);
    };

    if (scriptNote.nodeId == node.nodeID) {
        scriptKind = scriptNote.kind;
    }

    if (scriptKind == ScriptNote::Kind::Silent) {
        voicing.sound = NoteScheduler::Sound::Silent;
    }

    if (mod.isActive() && mod.walker.target != -1) {
        modulatorNode = nodes.find(mod.walker.target);
    }

    if (mod.walker.alternativeTarget != -1) {
        alternativeModulatorNode = nodes.find(mod.walker.alternativeTarget);
    }

    nextTarget      = traversalLogic.peekNextTarget(nodes);
    tempoMultiplier = traversalTempoMultiplier(traversalLogic, context);

    jassert(context.sampleRate > 0.0);

    overrideVoicing(node, traversalLogic, context, scriptNote, scriptKind);

    nodeCount     = traversalLogic.childSelector.nodeState.get(NodeStateSlot::Count, node.nodeID) + 1;
    danglingIndex = danglingArrowFor(node);
    transpose     = traversalLogic.traversal.transpose;

    if (alternativeNode != nullptr) {
        alternativeDanglingIndex = danglingArrowFor(*alternativeNode);
        arrowTiming              = resolveDuration(*alternativeNode, nextTarget, traversalLogic.primary.last, nodes, alternativeDanglingIndex);
    }
    else {
        arrowTiming = resolveDuration(node, nextTarget, traversalLogic.primary.last, nodes, danglingIndex);
    }

    duration = arrowTiming.duration;

    if (scriptKind == ScriptNote::Kind::Played) {
        const double scriptDuration = scriptNote.duration;

        duration = juce::jlimit(1.0, NodeInfo::maximumDurationMs, scriptDuration);
    }

    if (modulatorNode != nullptr && mod.walker.target != -1) {
        scaleByModulator(traversalLogic, nodes);
    }

    const double soundingLength = duration * arrowTiming.durationRatio;

    soundingDuration = juce::jlimit(0.0, NodeInfo::maximumDurationMs, soundingLength);

    applyBaseVoicing(voicing, traversalLogic.traversal, context, transpose);
}

NotePlan::ArrowTiming NotePlan::resolveDuration(const GraphSnapshot::Node& node, const GraphSnapshot::Node* nextTarget, int lastTargetId, const GraphSnapshot::NodeMap& nodes,
                                                int danglingIndex) noexcept [[clang::nonblocking]]
{
    ArrowTiming timing;

    if (!node.notes.empty() && node.notes[0].duration > 0) {
        timing.duration = node.notes[0].duration;
    }

    if (nextTarget != nullptr) {
        ArrowTiming connectionTiming { .duration = -1 };

        fillTimingToNext(node, connectionTiming, nextTarget);

        if (connectionTiming.duration > 0) {
            timing = connectionTiming;
        }
    }
    else if (NodeInfo::kindTraits[node.nodeType].isAlternative) {
        if (node.alternativeArrowDuration > 0) {
            timing = { node.alternativeArrowDuration, node.alternativeArrowDurationRatio };
        }
    }
    else {
        ArrowTiming danglingTiming { .duration = 0 };

        if (danglingIndex >= 0 && danglingIndex < static_cast<int>(node.danglingArrows.size())) {
            const GraphSnapshot::Node::DanglingArrow& dangling = node.danglingArrows[static_cast<std::size_t>(danglingIndex)];

            danglingTiming = { dangling.duration, dangling.durationRatio };
        }

        if (danglingTiming.duration > 0) {
            timing = danglingTiming;
        }
        else {
            const GraphSnapshot::Node* parentNode = nodes.find(lastTargetId);

            if (parentNode != nullptr) {
                const GraphSnapshot::Connection* const connection = parentNode->findConnection(node.nodeID);

                if (connection != nullptr && connection->duration > 0) {
                    timing = { connection->duration, connection->durationRatio };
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

void NotePlan::overrideVoicing(const GraphSnapshot::Node& node, const TraversalLogic& traversalLogic, const DispatchContext& context, const ScriptNote& scriptNote,
                               ScriptNote::Kind scriptKind)
{
    const int activeAlternativeId = traversalLogic.childSelector.nodeState.get(NodeStateSlot::ActiveAlternative, node.nodeID);

    if (activeAlternativeId != -1 && !node.notes.empty()) {
        const GraphSnapshot::Node* altNode = context.nodes.find(activeAlternativeId);

        if (altNode != nullptr) {
            alternativeNode = altNode;

            if (!altNode->notes.empty()) {
                voicing.pitchOverride    = altNode->notes[0].pitch;
                voicing.velocityOverride = altNode->notes[0].velocity;
            }
        }
    }

    if (scriptKind == ScriptNote::Kind::Played) {
        int voicedPitch = GraphSnapshot::Note::fallbackValue;

        if (!node.notes.empty()) {
            voicedPitch = node.notes[0].pitch;
        }

        if (voicing.pitchOverride >= 0) {
            voicedPitch = voicing.pitchOverride;
        }

        voicing.pitchOverride    = juce::jlimit(NodeInfo::minimumMidiPitch, NodeInfo::maximumMidiPitch, scriptNote.pitch);
        voicing.velocityOverride = juce::jlimit(NodeInfo::silentMidiVelocity, NodeInfo::maximumMidiVelocity, scriptNote.velocity);
        scriptTranspose          = voicing.pitchOverride - voicedPitch;
    }
}

void NotePlan::scaleByModulator(TraversalLogic& traversalLogic, const GraphSnapshot::NodeMap& nodes)
{
    const TraversalInfo::Key activeKey = traversalLogic.traversal.key;

    const GraphSnapshot::Node* modulatorValueNode = modulatorNode;

    if (alternativeModulatorNode != nullptr) {
        modulatorValueNode = alternativeModulatorNode;
    }

    const int modulatorCount = traversalLogic.childSelector.nodeState.get(NodeStateSlot::ModulatorCount, modulatorValueNode->nodeID) + 1;

    modulatorDanglingIndex = TraversalRule::selectDanglingArrow(*modulatorValueNode, modulatorCount, activeKey);
    nextModulatorTarget    = traversalLogic.decideNextModulator(nodes);

    const double modulatorDuration = resolveDuration(*modulatorValueNode, nextModulatorTarget, traversalLogic.mod.walker.last, nodes, modulatorDanglingIndex).duration;

    const double modulatorScale = modulatorDuration / NodeInfo::millisecondsPerSecond;
    const double scaledDuration = duration * modulatorScale;

    duration   = juce::jlimit(0.0, NodeInfo::maximumDurationMs, scaledDuration);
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

    return juce::jlimit(TraversalInfo::Settings::minimumTempoMultiplier, TraversalInfo::Settings::maximumTempoMultiplier, combinedMultiplier);
}

void NotePlan::fillTimingToNext(const GraphSnapshot::Node& node, ArrowTiming& connectionTiming, const GraphSnapshot::Node* nextTarget) noexcept [[clang::nonblocking]]
{
    if (NodeInfo::kindTraits[node.nodeType].isAlternative) {
        connectionTiming = { node.alternativeArrowDuration, node.alternativeArrowDurationRatio };
    }
    else {
        if (nextTarget->nodeType != NodeInfo::Kind::TraversalFlag) {
            const GraphSnapshot::Connection* const connection = node.findConnection(nextTarget->nodeID);

            if (connection != nullptr) {
                connectionTiming = { connection->duration, connection->durationRatio };
            }
        }
    }
}
