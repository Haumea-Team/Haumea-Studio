// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <stdio.h>
#include <string>
#include <vector>

// SA-MP textdraws on the client's 640x448 canvas, written as TextDrawCreate /
// CreatePlayerTextDraw calls.

enum TextDrawCodeTarget {
	TEXTDRAW_CODE_SAMP,
	TEXTDRAW_CODE_OPENMP,
};

enum {
	TD_FONT_BECKETT,	// 0..3 are text fonts
	TD_FONT_AHARONI,
	TD_FONT_BANK_GOTHIC,
	TD_FONT_PRICEDOWN,
	TD_FONT_SPRITE,	// text is "txd:texture"
	TD_FONT_PREVIEW,	// a 3D model
	// Not a textdraw: an editor-only reference image (text is its file), kept in the XML.
	TD_FONT_REFERENCE,
};

struct TextDraw
{
	char name[32];	// Pawn variable
	bool perPlayer;	// CreatePlayerTextDraw
	float x, y;
	std::string text;
	float letterX, letterY;	// TextDrawLetterSize
	float sizeX, sizeY;	// TextDrawTextSize
	int alignment;	// 1 left, 2 centre, 3 right
	unsigned int colour, boxColour, backgroundColour;	// 0xRRGGBBAA
	bool useBox;
	int shadow, outline;
	int font;
	bool proportional;
	bool selectable;
	int previewModel;
	float previewRotX, previewRotY, previewRotZ, previewZoom;
	int previewColour1, previewColour2;
	// Editor-only, saved in XML; legacy "// Haumea:" comments are still read.
	bool locked;
	bool hidden;	// still in the file
	std::string group;	// shared by textdraws edited together
	std::string board;	// artboard; "" is the first, Main
	// Shape settings, on each sprite of the shape so it stays editable:
	// "rounded x y w h ..." (textdraws_ui.cpp).
	std::string shape;
	// Preview for a server sprite registered dynamically by Pawn; relative to the
	// server's artwork folder. Pawn still uses mdl-ID.
	std::string serverTxd;
};

// Ruler guide: vertical at x, or horizontal at y; saved with the file.
struct TextDrawGuide
{
	std::string board;
	bool vertical;
	float at;
};
std::vector<TextDrawGuide> &GetTextDrawGuides(void);
void TextDrawGuidesChanged(void);	// marks unsaved, no undo step

// Boards in order, "" (Main) first when it has textdraws.
void TextDrawBoards(const std::vector<TextDraw> &tds, std::vector<std::string> &out);
// Suffix of a board's Pawn functions: Main, Login, Speedo2...
std::string TextDrawBoardSuffix(const std::string &board);

void InitTextDraw(TextDraw *td);	// the client's defaults

// Textdraws live in their own .pwn/.inc, apart from the map.
std::vector<TextDraw> &GetTextDraws(void);
void TextDrawsChanged(void);	// marks unsaved; an undo step follows
void TextDrawsReplacedByOthers(void);	// multiplayer: marks unsaved, resets undo
unsigned int TextDrawsChangeSeq(void);	// changes on every edit, undo and save
const char *GetTextDrawFilePath(void);	// "" while untitled
const char *GetTextDrawFileName(void);	// or "Untitled textdraws"
bool TextDrawFileHasUnsavedChanges(void);
void NewTextDrawFile(void);
bool OpenTextDrawFile(const char *path, std::string *error);
// Its editor XML is a textdraws document, or (without one) its code starts as ours always does.
bool IsTextDrawFile(const char *path);
bool SaveTextDrawFile(const char *path, std::string *error);	// nil or "": its own path
TextDrawCodeTarget GetTextDrawCodeTarget(void);
void SetTextDrawCodeTarget(TextDrawCodeTarget target);
void TextDrawCodeTargetChanged(void);	// marks unsaved, no undo step
std::string BuildTextDrawFileCode(const char *path);
std::string BuildTextDrawFileCode(const char *path, TextDrawCodeTarget target);
std::string TextDrawFilePrefix(const char *path);	// Haumea_<name>

// Separate undo from the map's.
void UpdateTextDrawsUndo(void);	// every frame: a finished edit becomes one step
bool UndoTextDraws(void);
bool RedoTextDraws(void);

// Textdraws in maps from before textdraw files: read-only, saved with the map
// until moved to a textdraw file.
std::vector<TextDraw> &GetMapTextDraws(void);
void ResetMapTextDraws(void);
std::string SuggestedTextDrawFilePath(const char *mapPath);
// Appends them to the textdraw file and saves it (to path if untitled; a
// different path is refused). Returns how many moved, or -1.
int MoveMapTextDrawsToFile(const char *path, std::string *error);

// Pawn for the map's read-only textdraws: header line, globals, the two functions.
bool HasTextDraws(void);
void WriteTextDrawsPawnHeader(FILE *f, const char *prefix);
void WriteTextDrawsPawnGlobals(FILE *f, const char *prefix);
void WriteTextDrawsPawnFunctions(FILE *f, const char *prefix);
// Parses TextDrawCreate / CreatePlayerTextDraw and setters. Returns how many were added.
int ImportTextDrawsFromSource(const std::string &source, std::vector<TextDraw> &out,
	std::vector<TextDrawGuide> *guides = nil);

// textdraws_ui.cpp: TextDraw mode edits the textdraw file on a canvas; map editing is off.
bool InTextDrawMode(void);
bool TextDrawModeHidesWorld(void);	// false for the frame the still is taken in
void EnterTextDrawMode(void);
void ExitTextDrawMode(void);
void TextDrawsZoom(int dir);	// 1 in, -1 out, 0 fit
float TextDrawsZoomPercent(void);
bool TextDrawsCanvasOption(int which);	// 0 grid, 1 snap, 2 rulers
void TextDrawsToggleCanvasOption(int which);
const char *TextDrawsBoardName(void);
void TextDrawsBoardMenu(void);
void TextDrawsCanvasSettings(void);
bool TextDrawsCanArrange(int command);	// 0-5 align, 6/7 space, 8/9 same size, 10/11 flip
void TextDrawsArrange(int command);
int TextDrawsAlignTo(void);	// 0 selection, 1 key object, 2 screen
void TextDrawsSetAlignTo(int to);
bool *TextDrawsFixedGap(void);
float *TextDrawsGap(void);
void TextDrawsFileCommand(int which);	// 0 new, 1 open, 2 save, 3 save as, 4 undo, 5 redo
void TextDrawsFileOptionsItems(void);
void TextDrawsAdd(int which);	// 0 text, 1 box, 2 sprite, 3 model, 4 image
void TextDrawsShapeMenu(void);	// a click adds one
void DrawTextDrawsWindow(void);
float TextDrawCanvasToScreen(float at, bool vertical, bool ruler);	// for UI scripts
float TextDrawCanvasZoom(void);	// 1 when it fits
int TextDrawsSelectedCount(void);
bool AddTextDrawImageLayer(const char *path);	// a dropped picture, in TextDraw mode
void DrawTextDrawsOverlay(void);
// Text colours per line as RRGGBBAA after ~colour~/~h~/~n~ (tests: --textdraw-colours).
std::string DescribeTextDrawColours(const TextDraw &td);
bool TextDrawSpriteTextureAvailable(const TextDraw &td);
void TextDrawsBeforeWorldRender(void);	// model previews, offscreen
void TextDrawsAfterWorldRender(void);	// takes the still frame
bool TextDrawModeShortcut(int action);	// true when handled
void SelectTextDraw(int index);	// enters TextDraw mode with it selected
// Asks about unsaved textdraws, then runs then (not on Cancel).
void RequestTextDrawFileClose(void (*then)(void));
void OfferMoveMapTextDraws(const char *mapPath);
// For a textdraw file opened as a map: asks about unsaved ones, then opens TextDraw mode.
void OpenTextDrawFileInEditor(const char *path);
// Settings stored with the editor's: recent files (quoted by the caller) and numbers.
const std::vector<std::string> &GetRecentTextDrawFiles(void);
void AddRecentTextDrawFile(const char *path);	// on top
bool LoadTextDrawSetting(const char *key, const char *value);	// false: not a textdraw setting
void SaveTextDrawSettings(FILE *f);

// Namaka's entry to the TextDraws window (textdraws_ui.cpp): op + key=value fields,
// answered as JSON members. agentbridge.cpp lists them.
#include <map>
bool TextDrawsAgent(const std::string &op, const std::map<std::string, std::string> &fields,
	std::string *json, std::string *error);
