module SequenceTree.Core;

import "JuceKit/StandardMacros.h";

NodeRowSlab::NodeRowSlab(int capacity)
{
    assert(capacity > 0);

    const std::size_t rowTotal    = static_cast<std::size_t>(capacity);
    const std::size_t bucketTotal = std::bit_ceil(rowTotal * bucketsPerRow);
    const std::size_t valueTotal  = rowTotal * cellsPerRow;

    values     .assign(valueTotal, 0);
    rowOfBucket.assign(bucketTotal, noRow);
    ownerOfRow .assign(rowTotal, noRow);
    nextRow    .assign(rowTotal, noRow);

    nodeOfRow.assign(rowTotal, NodeInfo::Id {});

    bucketMask   = bucketTotal - 1;
    bucketShift  = keyBits - std::countr_zero(bucketTotal);
    firstFreeRow = noRow;
    rowsInUse    = 0;

    resetAll();
}

void NodeRowSlab::release(int owner, int firstRow) noexcept [[clang::nonblocking]]
{
    int row = firstRow;

    while (row != noRow) {
        const std::size_t rowIndex = static_cast<std::size_t>(row);
        const std::size_t bucket   = findBucket(owner, nodeOfRow[rowIndex]);

        const int followingRow = nextRow[rowIndex];

        eraseBucket(bucket);

        ownerOfRow[rowIndex] = noRow;
        nextRow   [rowIndex] = firstFreeRow;
        firstFreeRow         = row;
        rowsInUse            = rowsInUse - 1;
        row                  = followingRow;
    }
}

void NodeRowSlab::resetAll() noexcept [[clang::nonblocking]]
{
    const int lastRow = static_cast<int>(nextRow.size()) - 1;

    const bool alreadyEmpty = rowsInUse == 0 && firstFreeRow != noRow;

    if (alreadyEmpty) {
        return;
    }

    std::ranges::fill(rowOfBucket, noRow);
    std::ranges::fill(ownerOfRow, noRow);

    for (int row = 0; row < lastRow; ++row) {
        nextRow[static_cast<std::size_t>(row)] = row + 1;
    }

    nextRow.back() = noRow;
    firstFreeRow   = 0;
    rowsInUse      = 0;
}

int NodeRowSlab::find(int owner, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    const std::size_t bucket = findBucket(owner, nodeId);
    return rowOfBucket[bucket];
}

int NodeRowSlab::claim(int owner, NodeInfo::Id nodeId, int& firstRow) noexcept [[clang::nonblocking]]
{
    const std::size_t bucket = findBucket(owner, nodeId);

    const int foundRow = rowOfBucket[bucket];

    if (foundRow != noRow) {
        return foundRow;
    }

    if (firstFreeRow == noRow) {
        ranOut = true;

        return noRow;
    }

    const std::size_t rowIndex    = static_cast<std::size_t>(firstFreeRow);
    const std::size_t valueOffset = rowIndex * cellsPerRow;

    const int claimedRow = firstFreeRow;

    int* const rowValues = values.data() + valueOffset;

    firstFreeRow         = nextRow[rowIndex];

    nextRow   [rowIndex] = firstRow;
    ownerOfRow[rowIndex] = owner;
    nodeOfRow [rowIndex] = nodeId;
    rowOfBucket[bucket]  = claimedRow;
    firstRow             = claimedRow;

    rowsInUse            = rowsInUse + 1;

    std::copy_n(defaultRowValues.data(), cellsPerRow, rowValues);

    return claimedRow;
}

std::size_t NodeRowSlab::findBucket(int owner, NodeInfo::Id nodeId) const noexcept [[clang::nonblocking]]
{
    const std::uint32_t nodeKey = static_cast<std::uint32_t>(std::to_underlying(nodeId));

    const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(owner)) << ownerKeyShift) | nodeKey;

    std::size_t bucket = (key * keyHashMultiplier) >> bucketShift;

    while (rowOfBucket[bucket] != noRow) {
        const std::size_t row = static_cast<std::size_t>(rowOfBucket[bucket]);

        if (ownerOfRow[row] == owner && nodeOfRow[row] == nodeId) {
            break;
        }

        bucket = (bucket + 1) & bucketMask;
    }

    return bucket;
}

void NodeRowSlab::eraseBucket(std::size_t bucket) noexcept [[clang::nonblocking]]
{
    std::size_t hole = bucket;
    std::size_t next = (bucket + 1) & bucketMask;

    rowOfBucket[hole] = noRow;

    while (rowOfBucket[next] != noRow) {
        const std::size_t row = static_cast<std::size_t>(rowOfBucket[next]);

        const std::uint32_t nodeKey = static_cast<std::uint32_t>(std::to_underlying(nodeOfRow[row]));

        const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ownerOfRow[row])) << ownerKeyShift) | nodeKey;

        const std::size_t home             = (key * keyHashMultiplier) >> bucketShift;
        const std::size_t distanceFromHome = (next - home) & bucketMask;
        const std::size_t distanceFromHole = (next - hole) & bucketMask;

        // Deleting one voice's row can hide another voice's counts because lookups stop at the
        // first empty bucket. Move a row into the gap only if its lookup would pass through it.
        if (distanceFromHome >= distanceFromHole) {
            rowOfBucket[hole] = rowOfBucket[next];
            rowOfBucket[next] = noRow;
            hole              = next;
        }

        next = (next + 1) & bucketMask;
    }
}
