// behaviours.h - what the things of a battle do in the way of their type.
//
// Each family of records (the goals of a mind, the units, the shots...) has a class with all that can be asked of one of them,
// and each type is an object of a class of its own that says only what it does otherwise than the one it is like. These
// objects never change: all that does is in the record.
//
// A record says of which type it is by a number, the type's mark. For the types of the disc that is the address of the table the
// game has for them, so a battle's memory stays as the game would leave it; nothing reads the table there. An address is named
// only where a type's object is made, and goes when the records are ours.
#pragma once
#include "game/recompiled/rec.h"
#include <algorithm>
#include <vector>

struct Behaviour {
    u32 mark;
    explicit constexpr Behaviour(u32 its_mark) : mark(its_mark) {}
};

void mark_is_unknown(const char* family, u32 mark);     // says so, once

// All the types of a family, to be found by their marks
template <class Type> class Behaviours {
public:
    // `none` stands for a record whose mark no type has: it does nothing and answers no
    Behaviours(const char* family, std::vector<const Type*> all, const Type& none)
        : family_(family), types_(std::move(all)), none_(none) {
        std::sort(types_.begin(), types_.end(), [](const Type* a, const Type* b) { return a->mark < b->mark; });
    }
    const Type& marked(u32 mark) const {
        if (const Type* its = find(mark)) return *its;
        mark_is_unknown(family_, mark);
        return none_;
    }
    const Type* find(u32 mark) const {                                  // null: no type has it
        const auto is_before = [](const Type* type, u32 wanted) { return type->mark < wanted; };
        const auto found = std::lower_bound(types_.begin(), types_.end(), mark, is_before);
        return found != types_.end() && (*found)->mark == mark ? *found : nullptr;
    }

private:
    const char* family_;                    // its name in the log
    std::vector<const Type*> types_;
    const Type& none_;
};
