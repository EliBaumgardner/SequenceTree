module SequenceTree.Core;

import "JuceKit/StandardMacros.h";
import "JuceKit/TrustedNonblocking.h";

void NodeStateTable::bind(NodeRowSlab& sharedRows, int rowOwner) noexcept [[clang::nonblocking]]
{
    rows            = &sharedRows;
    owner           = rowOwner;
    firstRow        = NodeRowSlab::noRow;
    outOfRangeSinks = {};
    outOfRows       = false;
}

void NodeStateTable::clear() noexcept [[clang::nonblocking]]
{
    if (rows == nullptr) {
        return;
    }

    rows->release(owner, firstRow);

    firstRow        = NodeRowSlab::noRow;
    outOfRangeSinks = {};
    outOfRows       = false;
}

void NodeStateTable::restoreFrom(const NodeStateTable& source) noexcept [[clang::nonblocking]]
{
    int sourceRow = source.firstRow;

    if (this == &source || rows == nullptr || source.rows == nullptr) {
        return;
    }

    clear();

    outOfRows       = source.outOfRows;
    outOfRangeSinks = source.outOfRangeSinks;

    while (sourceRow != NodeRowSlab::noRow) {
        const std::size_t index = static_cast<std::size_t>(sourceRow);

        const NodeInfo::Id nodeId = source.rows->nodeOfRow[index];

        const int row = rows->claim(owner, nodeId, firstRow);

        if (row == NodeRowSlab::noRow) {
            outOfRows = true;

            return;
        }

        const auto* from = source.rows->values.data() + index * cellsPerRow;

        auto* to = rows->values.data() + static_cast<std::size_t>(row) * cellsPerRow;

        std::copy_n(from, cellsPerRow, to);

        sourceRow = source.rows->nextRow[index];
    }
}

int NodeStateTable::get(NodeStateSlot slot, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    const std::size_t cell = static_cast<std::size_t>(slot);

    const int* const count = findCell(cell, nodeId);

    if (count == nullptr && outOfRows) {
        return limitReachedCount;
    }

    if (count == nullptr) {
        return 0;
    }

    return *count;
}

int& NodeStateTable::ref(NodeStateSlot slot, NodeInfo::Id nodeId) noexcept [[clang::nonblocking]]
{
    const std::size_t cell = static_cast<std::size_t>(slot);

    int* const count = claimCell(cell, nodeId);

    if (count != nullptr) {
        return *count;
    }

    outOfRangeSinks[slot] = 0;

    if (outOfRows) {
        outOfRangeSinks[slot] = limitReachedCount;
    }

    return outOfRangeSinks[slot];
}

int NodeStateTable::increment(NodeStateSlot slot, NodeInfo::Id nodeId) noexcept [[clang::nonblocking]]
{
    const std::size_t cell = static_cast<std::size_t>(slot);

    int* const count = claimCell(cell, nodeId);

    if (count == nullptr && outOfRows) {
        return limitReachedCount;
    }

    if (count == nullptr) {
        return 0;
    }

    if (*count < std::numeric_limits<int>::max()) {
        ++*count;
    }

    return *count;
}

void NodeStateTable::set(NodeStateSlot slot, NodeInfo::Id nodeId, int value) noexcept [[clang::nonblocking]]
{
    const std::size_t cell = static_cast<std::size_t>(slot);

    int* const count = claimCell(cell, nodeId);

    if (count == nullptr) {
        return;
    }

    *count = value;
}

std::optional<NodeInfo::Id> NodeStateTable::getChoice(NodeChoiceSlot slot, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    const std::size_t cell = choiceCellStart + static_cast<std::size_t>(slot);

    const int* const choice = findCell(cell, nodeId);

    if (choice == nullptr || *choice == NodeRowSlab::emptyNodeCell) {
        return std::nullopt;
    }

    return NodeInfo::Id { *choice };
}

AlternativeVoice NodeStateTable::getVoice(NodeInfo::Id hostId) const noexcept [[clang::nonblocking]]
{
    const int* const voice = findCell(voiceCell, hostId);

    if (voice == nullptr || *voice == NodeRowSlab::emptyNodeCell) {
        return NoVoiceChosen {};
    }

    if (*voice == hostVoiceCell) {
        return HostVoice {};
    }

    return NodeInfo::Id { *voice };
}

void NodeStateTable::setChoice(NodeChoiceSlot slot, NodeInfo::Id nodeId, std::optional<NodeInfo::Id> choice) noexcept [[clang::nonblocking]]
{
    const std::size_t cell = choiceCellStart + static_cast<std::size_t>(slot);

    int* const stored = claimCell(cell, nodeId);

    if (stored == nullptr) {
        return;
    }

    *stored = NodeRowSlab::emptyNodeCell;

    if (choice.has_value()) {
        *stored = std::to_underlying(*choice);
    }
}

void NodeStateTable::setVoice(NodeInfo::Id hostId, AlternativeVoice voice) noexcept [[clang::nonblocking]]
{
    const NodeInfo::Id* const alternative = std::get_if<NodeInfo::Id>(&voice);

    int* const stored = claimCell(voiceCell, hostId);

    if (stored == nullptr) {
        return;
    }

    *stored = NodeRowSlab::emptyNodeCell;

    if (std::holds_alternative<HostVoice>(voice)) {
        *stored = hostVoiceCell;
    }

    if (alternative != nullptr) {
        *stored = std::to_underlying(*alternative);
    }
}

const int* NodeStateTable::findCell(std::size_t cell, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    if (!isAddressable(nodeId)) {
        return nullptr;
    }

    const int row = rows->find(owner, nodeId);

    if (row == NodeRowSlab::noRow) {
        return nullptr;
    }

    const std::size_t rowStart = static_cast<std::size_t>(row) * cellsPerRow;

    return rows->values.data() + rowStart + cell;
}

int* NodeStateTable::claimCell(std::size_t cell, NodeInfo::Id nodeId) noexcept [[clang::nonblocking]]
{
    if (!isAddressable(nodeId)) {
        return nullptr;
    }

    const int row = rows->claim(owner, nodeId, firstRow);

    if (row == NodeRowSlab::noRow) {
        outOfRows = true;

        return nullptr;
    }

    const std::size_t rowStart = static_cast<std::size_t>(row) * cellsPerRow;

    return rows->values.data() + rowStart + cell;
}

bool NodeStateTable::isAddressable(NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    if (rows == nullptr) {
        return false;
    }

    const bool inRange = std::to_underlying(nodeId) >= 0;

    TRUSTED_NONBLOCKING(assert(inRange && "node id is negative"));

    return inRange;
}
