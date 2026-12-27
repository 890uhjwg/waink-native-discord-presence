// Detours on the title's functions, written by hand: no hooking library.
//
// A detour replaces a function's first whole instructions (at least five bytes) with a jump to a
// stub near it, which jumps to the hook; the hook calls a trampoline that runs the replaced
// instructions and jumps back behind them. Only instructions known to be position-independent are
// moved (the pushes, `sub rsp` and register moves that native handlers start with), so a function
// that starts with anything else, such as another mod's jump, is refused and left alone.
#pragma once

#include <cstddef>
#include <cstdint>

namespace nrp::hook {

// How many bytes of whole, movable instructions at `code` cover at least `minimum` bytes, or 0 when
// one of them is not one this file knows to be movable.
std::size_t movable_length(const std::uint8_t* code, std::size_t minimum = 5);

// Puts `hook` in front of the function at `target`. `*original` is set to the trampoline (what the
// hook calls for the original) before the jump goes in, so a call that races the install still
// finds it. False, and nothing changed, when the function's start is not movable or no memory is
// free within reach.
bool detour(void* target, void* hook, void** original);

} // namespace nrp::hook
