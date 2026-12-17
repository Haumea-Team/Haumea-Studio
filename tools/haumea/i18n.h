#pragma once

#include <string>
#include <vector>

// _("Size"): the text in the user's language, else English (the key).
// "Text##id" and "Text###id" are looked up as "Text" and keep their suffix.
const char *Translate(const char *text);
#define _(text) Translate(text)

// For static tables built before the catalog loads: stays English; call
// _(entry) where it is drawn.
#define N_(text) text

// Label that is also an ImGui ID: translated text + "###" + English, so the ID
// is the same in every language. L("Object Info") is "Objet###Object Info".
// Valid until the language changes (frame start); pass it straight to ImGui.
const char *Label(const char *english);
#define L(text) Label(text)

// LI(icon, "Tools") = icon + " " + _("Tools") + "###Tools" (IDs);
// TI(icon, "Copy as Pawn") = icon + " " + _(text) (non-IDs). The icon stays out
// of the catalog key. Cached per literal pair, valid like L().
const char *LabelIcon(const char *icon, const char *english);
const char *TextIcon(const char *icon, const char *english);
#define LI(icon, text) LabelIcon(icon, text)
#define TI(icon, text) TextIcon(icon, text)

// Catalogs are lang/<code>.po; every one found is a language.
struct I18nLanguage {
	std::string code;	// "pt-BR", the .po file name
	std::string name;	// from the catalog's Language-Name header
};

const std::vector<I18nLanguage> &I18nLanguages(void);

// Once at startup, before the first frame. Old imgui.ini layouts need no
// migration: L()/LI() move a window's saved state from its untranslated title
// to the ### ID the first time the label is built.
void I18nInit(void);

// "auto" (OS language if a catalog matches, else English), "en", or a catalog
// code. Applied at the next I18nNewFrame().
const char *I18nGetLanguage(void);
void I18nSetLanguage(const char *preference);
// In use; "en" when none.
const char *I18nActiveLanguage(void);

// Once per frame before drawing: applies a changed preference.
void I18nNewFrame(void);

// For tests: replaces the active catalog. Entries whose printf conversions
// differ from the English are dropped.
bool I18nLoadCatalogText(const std::string &po, int *dropped = nullptr);

bool uiLanguagePreferences(void);	// true when the choice changed

// Codepoints the installed catalogs use, so the font atlas bakes exactly those.
// ASCII is already covered.
void I18nCatalogCodepoints(std::vector<unsigned int> &out);
