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

// Where the jump at `code` goes: jmp rel32, jmp [rip+rel32] (VISE's and this file's jmp [rip+0] with the
// address after it), or mov rax, imm64 then jmp rax. 0 when `code` does not start with one, or a pointer it
// goes through cannot be read.
std::uintptr_t jump_target(const std::uint8_t* code);

// Where execution goes from `code` through up to `hops` jumps (another mod's stub is a jump too): the
// first address that is not a jump. `code` itself when it is not one.
std::uintptr_t follow_jumps(std::uintptr_t code, int hops = 4);

// Whether `live` is `original` with other mods' hooks written over it: every byte that differs lies in
// a jump (as jump_target reads them) that starts on a changed byte, or on the first byte, which may be
// the function's own jump retargeted, or in the NOP or INT3 padding a hook leaves after its jump; and at
// least `same` bytes outside them are unchanged. False when nothing differs: that is no hook.
bool only_hooks_differ(const std::uint8_t* live, const std::uint8_t* original, std::size_t n, std::size_t same);

} // namespace nrp::hook
