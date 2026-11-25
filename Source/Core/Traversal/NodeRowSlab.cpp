#include "NodeRowSlab.h"

#include <algorithm>
#include <bit>

void NodeRowSlab::prepare(int capacity)
{
    const std::size_t rowTotal    = static_cast<std::size_t>(capacity);
    const std::size_t bucketTotal = std::bit_ceil(rowTotal * bucketsPerRow);
    const std::size_t valueTotal  = rowTotal * slotCount;

    if (ownerOfRow.size() == rowTotal) {
        resetAll();

        return;
    }

    values     .assign(valueTotal, 0);
    rowOfBucket.assign(bucketTotal, noRow);
    ownerOfRow .assign(rowTotal, noRow);
    nodeOfRow  .assign(rowTotal, noRow);
    nextRow    .assign(rowTotal, noRow);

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

    const bool alreadyEmpty = nextRow.empty() || (rowsInUse == 0 && firstFreeRow != noRow);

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

int NodeRowSlab::find(int owner, int nodeId) const noexcept [[clang::nonblocking]]
{
    if (rowOfBucket.empty()) {
        return noRow;
    }

    const std::size_t bucket = findBucket(owner, nodeId);

    return rowOfBucket[bucket];
}

int NodeRowSlab::claim(int owner, int nodeId, int& firstRow) noexcept [[clang::nonblocking]]
{
    if (rowOfBucket.empty()) {
        return noRow;
    }

    const std::size_t bucket = findBucket(owner, nodeId);

    const int foundRow = rowOfBucket[bucket];

    if (foundRow != noRow) {
        return foundRow;
    }

    if (firstFreeRow == noRow) {
        return noRow;
    }

    const std::size_t rowIndex    = static_cast<std::size_t>(firstFreeRow);
    const std::size_t valueOffset = rowIndex * slotCount;

    const int claimedRow = firstFreeRow;

    int* const rowValues = values.data() + valueOffset;

    firstFreeRow         = nextRow[rowIndex];
    nextRow   [rowIndex] = firstRow;
    ownerOfRow[rowIndex] = owner;
    nodeOfRow [rowIndex] = nodeId;
    rowOfBucket[bucket]  = claimedRow;
    firstRow             = claimedRow;
    rowsInUse            = rowsInUse + 1;

    std::copy_n(defaultRowValues.data(), slotCount, rowValues);

    return claimedRow;
}

std::size_t NodeRowSlab::findBucket(int owner, int nodeId) const noexcept [[clang::nonblocking]]
{
    const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(owner)) << ownerKeyShift) | static_cast<std::uint32_t>(nodeId);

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

        const std::uint64_t key = (static_cast<std::uint64_t>(static_cast<std::uint32_t>(ownerOfRow[row])) << ownerKeyShift) | static_cast<std::uint32_t>(nodeOfRow[row]);

        const std::size_t home             = (key * keyHashMultiplier) >> bucketShift;
        const std::size_t distanceFromHome = (next - home) & bucketMask;
        const std::size_t distanceFromHole = (next - hole) & bucketMask;

        if (distanceFromHome >= distanceFromHole) {
            rowOfBucket[hole] = rowOfBucket[next];
            rowOfBucket[next] = noRow;
            hole              = next;
        }

        next = (next + 1) & bucketMask;
    }
}
