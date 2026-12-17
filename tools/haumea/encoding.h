// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <string>

// Pawn map text encodings. The editor works in UTF-8 (ImGui, the agent). SA-MP
// and open.mp draw string bytes with the game's Windows-1252 font, so .pwn
// defaults to it (as pawno and Texture Studio write). UTF-8 maps stay UTF-8 so
// they save unchanged.

enum PawnTextEncoding {
	PAWN_TEXT_CP1252,	// what the client draws; the default
	PAWN_TEXT_UTF8,
};

bool IsValidUtf8(const std::string &s);
std::string Cp1252ToUtf8(const std::string &s);
// Unencodable characters become '?' and set *lossy.
std::string Utf8ToCp1252(const std::string &s, bool *lossy = nullptr);
// Whether every character has a Windows-1252 byte, plus the ones that don't
// (each once, as UTF-8).
bool Cp1252CanEncode(const std::string &utf8);
std::string Cp1252Unencodable(const std::string &utf8);
bool IsAscii(const char *s);

// Saved in the map's XML companion; legacy headers are still read.
PawnTextEncoding GetPawnTextEncoding(void);
void SetPawnTextEncoding(PawnTextEncoding encoding);
const char *PawnTextEncodingName(PawnTextEncoding encoding);

// Decodes to UTF-8. Encoding: the header line if any, else Windows-1252 when
// not valid UTF-8 (pawno, Texture Studio), UTF-8 when it has non-ASCII UTF-8, else the default.
std::string DecodePawnFileText(const std::string &raw, PawnTextEncoding *encoding);
// Of the last ImportPawnSource.
PawnTextEncoding GetLastImportTextEncoding(void);
std::string EncodePawnFileText(const std::string &utf8, PawnTextEncoding encoding, bool *lossy = nullptr);
