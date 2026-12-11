#pragma once

#include "Core/TrustedNonblocking.h"

#include <cstddef>
#include <vector>

/*
    A list for the audio thread, which may not allocate: its room is reserved once, when it is
    made, and adding an item when that room is used up is refused instead of growing the list.
    Everything else reads as an ordinary list: walking it, indexing it, taking from the end and
    clearing it all keep the room it has. It cannot be copied, because a copy would start without
    the reserved room.

    Playback keeps its sounding notes and its per-block scratch lists in one. Whoever adds decides
    what a refusal means: a note that finds no room is reported, a scratch entry is left out.
*/

template <typename Item>
class BoundedList : private std::vector<Item>
{
public:

    explicit BoundedList(std::size_t capacity)
    {
        this->reserve(capacity);
    }

    BoundedList           (const BoundedList&) = delete;
    BoundedList& operator=(const BoundedList&) = delete;

    bool push(const Item& item) noexcept [[clang::nonblocking]]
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
