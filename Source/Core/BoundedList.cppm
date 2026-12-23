export module SequenceTree.Core:BoundedList;

import "Core/TrustedNonblocking.h";
import std;

/*
    BoundedList reserves storage before playback so the audio thread can add items without
    allocating memory. Playback uses these lists for the notes that are sounding and for the ids it
    gathers while handling one block, such as the trees that a node's arrows start.

    When the list is full, BoundedList::push returns false. The caller decides how to handle the
    missing item. Clearing the list keeps the storage available for reuse.
*/

export template <typename Item>
class BoundedList : private std::vector<Item>
{
public:

    explicit BoundedList(std::size_t capacity)
    {
        this->reserve(capacity);
    }

    BoundedList           (const BoundedList&) = delete;
    BoundedList& operator=(const BoundedList&) = delete;

    [[nodiscard]] bool push(const Item& item) noexcept [[clang::nonblocking]]
    {
        if (this->size() >= this->capacity()) {
            return false;
        }

        TRUSTED_NONBLOCKING(this->push_back(item));

        return true;
    }

    using std::vector<Item>::begin;
    using std::vector<Item>::end;
    using std::vector<Item>::front;
    using std::vector<Item>::back;
    using std::vector<Item>::operator[];

    using std::vector<Item>::size;
    using std::vector<Item>::capacity;
    using std::vector<Item>::empty;

    using std::vector<Item>::pop_back;
    using std::vector<Item>::clear;
};
