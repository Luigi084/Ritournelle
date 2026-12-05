// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>

namespace rt::device {

// The MiniLab 3 display shows 7-bit ASCII only (labsupport turns anything else into '?').
// toOledAscii() writes UTF-8 text with Latin letters: accents are removed (é -> e, ß -> ss), Cyrillic is
// transliterated (Привет -> Privet), typographic punctuation is simplified (« » -> ", … -> ...), full-width
// forms become ASCII. Characters without a Latin form (Chinese, Japanese, emoji...) become '?' and are
// counted in *unmapped. Invalid UTF-8 bytes also become '?'.
std::string toOledAscii(const std::string& utf8, int* unmapped = nullptr);

// True when every character of the text has a Latin form: the text reads well on the display.
// Used to fall back to the English text when a translation does not (Chinese, Japanese...).
bool readsOnOled(const std::string& utf8);

} // namespace rt::device
