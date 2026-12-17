// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef MATERIALTEXT_H
#define MATERIALTEXT_H

#include <string>
#include <vector>

struct ObjectMaterialOverride;

// SA-MP object material text rasteriser. The 0.3.7 client draws
// SetObjectMaterialText with D3DXCreateFont/ID3DXFont::DrawText into a target
// cleared to the background colour; this reproduces it with stb_truetype and
// the same Windows fonts so the preview matches the game.

// OBJECT_MATERIAL_SIZE_* to texture size. False for codes the client rejects
// (it never creates the texture).
bool GetMaterialTextDimensions(int materialSize, int *width, int *height);

// The caller owns the image.
rw::Image *RenderMaterialTextImage(const ObjectMaterialOverride &material);

// Installed font families, sorted case-insensitively.
const std::vector<std::string> &GetMaterialFontFamilies(void);

// Which face the preview uses for a font name: the font, a metric-compatible
// free substitute (Liberation Sans for Arial), or a fallback.
enum { MATERIAL_FONT_FOUND, MATERIAL_FONT_SUBSTITUTE, MATERIAL_FONT_MISSING };
int DescribeMaterialFont(const char *fontName, bool bold, std::string *description);

// Forgets the font index so newly installed fonts are found.
void RescanMaterialFonts(void);
// Per-user fonts folder (SA-MP's fonts, free substitutes, user .ttf files);
// bundled fonts are copied there at start.
std::string GetMaterialUserFontsDir(void);
void InstallBundledMaterialFonts(void);

#endif
