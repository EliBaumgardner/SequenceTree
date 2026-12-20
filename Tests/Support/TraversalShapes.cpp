module SequenceTree.CoreTestSupport;

import SequenceTree.Core;
import std;

GraphSnapshot::Node makeNode(int id, std::optional<int> parentId, NodeInfo::Kind type, int countLimit, const std::vector<int>& childIds)
{
    GraphSnapshot::Node node;

    node.nodeID            = NodeInfo::Id { id };
    node.nodeType          = type;
    node.countLimit        = countLimit;
    node.switchCountLimit  = 1;
    node.subLoopCountLimit = 1;

    if (parentId.has_value()) {
        node.parentId = NodeInfo::Id { *parentId };
    }

    for (int childId : childIds) {
        GraphSnapshot::Connection connection;

        connection.childId  = NodeInfo::Id { childId };
        connection.duration = 500;

        node.connections.push_back(connection);
    }

    return node;
}

GraphSnapshot::NodeMap makeMap(const std::vector<GraphSnapshot::Node>& nodes)
{
    GraphSnapshot::NodeMap map;

    for (const GraphSnapshot::Node& node : nodes) {
        map.sortedById.push_back(std::make_shared<const GraphSnapshot::Node>(node));
    }

    std::ranges::sort(map.sortedById, {}, GraphSnapshot::NodeMap::idOf);

    return map;
}

GraphSnapshot::NodeMap mirrorAsModulators(const GraphSnapshot::NodeMap& tree)
{
    GraphSnapshot::NodeMap mirror;

    for (const auto& node : tree.sortedById) {
        GraphSnapshot::Node modulator = *node;

        switch (node->nodeType) {
            case NodeInfo::Kind::Root:
                modulator.nodeType = NodeInfo::Kind::ModulatorRoot;
                break;

            case NodeInfo::Kind::Node:
                modulator.nodeType = NodeInfo::Kind::Modulator;
                break;

            case NodeInfo::Kind::Alternative:
                modulator.nodeType = NodeInfo::Kind::AlternativeModulator;
                break;

            default:
                break;
        }

        mirror.sortedById.push_back(std::make_shared<const GraphSnapshot::Node>(modulator));
    }

    return mirror;
}

GraphSnapshot::NodeMap chainShape()
{
    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, { 3 }),
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {})
    });
}

GraphSnapshot::NodeMap countLimitShape()
{
    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 3 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, {}),
        makeNode(3, 1, NodeInfo::Kind::Node,     2, {})
    });
}

GraphSnapshot::NodeMap switchCountShape()
{
    GraphSnapshot::Node held = makeNode(2, 1, NodeInfo::Kind::Node, 2, {});

    held.switchCountLimit = 3;

    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 3 }),
        held,
        makeNode(3, 1, NodeInfo::Kind::Node,     1, {})
    });
}

GraphSnapshot::NodeMap subLoopShape()
{
    GraphSnapshot::Node loopEntry = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3 });

    loopEntry.subLoopCountLimit = 2;

    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        loopEntry,
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {})
    });
}

GraphSnapshot::NodeMap subLoopWithAlternativeShape()
{
    GraphSnapshot::Node loopEntry   = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3, 10 });
    GraphSnapshot::Node alternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, {});

    loopEntry.subLoopCountLimit   = 2;
    loopEntry.alternativeRootId = NodeInfo::Id { 10 };
    alternative.alternativeRootId = NodeInfo::Id { 10 };

    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        loopEntry,
        makeNode(3, 2, NodeInfo::Kind::Node,     1, {}),
        alternative
    });
}

GraphSnapshot::NodeMap triggerLimitShape()
{
    GraphSnapshot::Node spent = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});

    spent.triggerLimit = 2;

    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        spent
    });
}

GraphSnapshot::NodeMap alternativeShape(int firstAlternativeSwitchLimit)
{
    GraphSnapshot::Node host              = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 10 });
    GraphSnapshot::Node firstAlternative  = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, { 11 });
    GraphSnapshot::Node secondAlternative = makeNode(11, 10, NodeInfo::Kind::Alternative, 1, {});

    host.alternativeRootId = NodeInfo::Id { 10 };
    firstAlternative.alternativeRootId = NodeInfo::Id { 10 };
    firstAlternative.switchCountLimit   = firstAlternativeSwitchLimit;
    secondAlternative.alternativeRootId = NodeInfo::Id { 10 };

    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        host,
        firstAlternative,
        secondAlternative
    });
}

GraphSnapshot::NodeMap hostHoldWithAlternativeShape()
{
    GraphSnapshot::Node host        = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3, 4, 10 });
    GraphSnapshot::Node held        = makeNode(3, 2, NodeInfo::Kind::Node, 2, {});
    GraphSnapshot::Node alternative = makeNode(10, 2, NodeInfo::Kind::Alternative, 1, {});

    host.alternativeRootId = NodeInfo::Id { 10 };
    held.switchCountLimit         = 3;
    alternative.alternativeRootId = NodeInfo::Id { 10 };

    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        host,
        held,
        makeNode(4, 2, NodeInfo::Kind::Node,     1, {}),
        alternative
    });
}

GraphSnapshot::NodeMap encapsulationShape()
{
    GraphSnapshot::Node entry  = makeNode(2, 1, NodeInfo::Kind::Node, 1, { 3 });
    GraphSnapshot::Node member = makeNode(3, 2, NodeInfo::Kind::Node, 1, { 4 });

    entry.encapsulationEntryId = NodeInfo::Id { 2 };
    entry.subLoopCountLimit     = 2;
    member.encapsulationEntryId = NodeInfo::Id { 2 };

    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        entry,
        member,
        makeNode(4, 3, NodeInfo::Kind::Node,     1, {})
    });
}

GraphSnapshot::NodeMap stepIntoTreeShape(int foreignLoopLimit)
{
    GraphSnapshot::Node foreignRoot = makeNode(5, 2, NodeInfo::Kind::Root, 1, { 6 });

    foreignRoot.subLoopCountLimit = foreignLoopLimit;

    return makeMap({
        makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2 }),
        makeNode(2, 1, NodeInfo::Kind::Node,     1, { 5 }),
        foreignRoot,
        makeNode(6, 5, NodeInfo::Kind::Node,     1, {})
    });
}

GraphSnapshot::NodeMap alternativeShapeWithTreeJump(int jumpOwnerId, int foreignRootLimit)
{
    const NodeInfo::Id jumpOwner { jumpOwnerId };

    std::vector<GraphSnapshot::Node> withForeignTree;

    for (const auto& node : alternativeShape(1).sortedById) {
        withForeignTree.push_back(*node);
    }

    for (GraphSnapshot::Node& node : withForeignTree) {
        if (node.nodeID == jumpOwner) {
            GraphSnapshot::Connection jump;

            jump.childId    = NodeInfo::Id { 5 };
            jump.duration   = 500;
            jump.isTreeJump = true;

            node.connections.push_back(jump);
        }
    }

    withForeignTree.push_back(makeNode(5, std::nullopt, NodeInfo::Kind::Root, foreignRootLimit, { 6 }));
    withForeignTree.push_back(makeNode(6, 5, NodeInfo::Kind::Node,     1,                {}));

    return makeMap(withForeignTree);
}

GraphSnapshot::NodeMap weightedShape()
{
    GraphSnapshot::Node weightedRoot = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 3 });
    GraphSnapshot::Node heavy        = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});
    GraphSnapshot::Node light        = makeNode(3, 1, NodeInfo::Kind::Node, 1, {});

    heavy.probability = 70;
    light.probability = 30;

    return makeMap({ weightedRoot, heavy, light });
}

GraphSnapshot::NodeMap weightedShapeWith(int firstProbability, int secondProbability)
{
    GraphSnapshot::Node weightedRoot = makeNode(1, std::nullopt, NodeInfo::Kind::Root, 1, { 2, 3 });
    GraphSnapshot::Node first        = makeNode(2, 1, NodeInfo::Kind::Node, 1, {});
    GraphSnapshot::Node second       = makeNode(3, 1, NodeInfo::Kind::Node, 1, {});

    first.probability  = firstProbability;
    second.probability = secondProbability;

    return makeMap({ weightedRoot, first, second });
}
