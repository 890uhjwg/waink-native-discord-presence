// Shorter song, artist and podcast text, so the radio fits Discord's 128 bytes a line. Rules, not a
// list: they work on every song and episode the radio wheel can show.
//
//   artist  "MADONNA FT. NICKI MINAJ & M.I.A."        -> "Madonna"
//           "JOSÉ LUIS RODRÍGUEZ"                      -> "José Luis Rodríguez"
//   title   "Run No More (A Vuo Mo)"                   -> "Run No More"
//           "Episode #402 - Family"                    -> "#402 Family"
#pragma once

#include <cstddef>
#include <string>

namespace nrp::shorten {

// The lead artist: what comes before "ft.", "feat.", "featuring", "with", "x" or "vs." (any case).
// Written all in capitals, as the game writes artists, it is given ordinary capitals when
// `title_case`: acronyms (M.I.A., DJ, TLC, A$AP, 38) and Roman numerals stay as they are.
std::string artist(const std::string& text, bool title_case);

// The title less what follows it in brackets, and less a " - Remastered" style suffix; a podcast's
// "Episode #402 - Family" as "#402 Family". Longer than `max` bytes (0: no limit), it is cut at a
// word and ends in "…".
std::string title(const std::string& text, std::size_t max);

// Capitals as in a name: "KOOL & THE GANG" -> "Kool & the Gang".
std::string name_case(const std::string& text);

} // namespace nrp::shorten
