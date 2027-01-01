// SPDX-License-Identifier: GPL-2.0-or-later
#include "haumea.h"
#include "clientscreens.h"
#include "encoding.h"
#include "i18n.h"
#include "icons.h"
#include "textdraws.h"
#include "workspace.h"
#include "imgui_internal.h"	// MenuItemEx

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

extern ImFont *gClientFont;	// style.cpp

namespace {

enum Kind { DIALOG, MENU, GAMETEXT, CHAT, BUBBLE, NUM_KINDS };
const char *const gKindNames[NUM_KINDS] = { N_("Dialog"), N_("Menu"), N_("Game text"), N_("Chat message"), N_("Chat bubble") };
const char *const gKindKeys[NUM_KINDS] = { "dialog", "menu", "gametext", "chat", "bubble" };
// The first part of each one's Pawn names: with 16 letters of name and the
// longest ending they stay within Pawn's 31.
const char *const gKindPrefix[NUM_KINDS] = { "Dialog", "Menu", "Text", "Chat", "Bubble" };

enum { DS_MSGBOX, DS_INPUT, DS_LIST, DS_PASSWORD, DS_TABLIST, DS_TABLIST_HEADERS, NUM_DIALOG_STYLES };
const char *const gDialogStyles[NUM_DIALOG_STYLES] = { "DIALOG_STYLE_MSGBOX", "DIALOG_STYLE_INPUT", "DIALOG_STYLE_LIST",
	"DIALOG_STYLE_PASSWORD", "DIALOG_STYLE_TABLIST", "DIALOG_STYLE_TABLIST_HEADERS" };

const int MENU_ROWS = 12;	// CMenu's items
const int MENU_TEXT = 31;	// AddMenuItem's MAX_MENU_TEXT_SIZE, 32 with the end
const int NAME_LENGTH = 16;
const int NUM_NATIVE_TEXTS = 7;	// game text styles 0 to 6; the others are GameText+'s
const int NUM_GAME_TEXTS = 18;

struct MenuRow { std::string text[2]; bool disabled = false; };

struct Screen {
	int kind = DIALOG;
	std::string name;
	std::string title;	// dialog, menu
	std::string text;	// the dialog's body, the game text, the messages (one a line), the bubble
	// Dialog
	int style = DS_MSGBOX, id = 1;
	std::string button[2];
	// Menu, on the game's 640x448 screen
	int columns = 1;
	float x = 200.0f, y = 100.0f, width[2] = { 150.0f, 100.0f };
	std::string header[2];
	std::vector<MenuRow> rows;
	// Game text (its style is gameStyle), bubble, message
	int gameStyle = 3, ms = 5000;
	unsigned int colour = 0xFFFFFFFF;	// 0xRRGGBBAA
	float distance = 20.0f;
};

std::vector<Screen> gScreens;
int gSelected = -1;
bool gLoaded, gDirty;
double gLastSave;
struct Step { std::vector<Screen> screens; int selected; };
std::vector<Step> gUndo, gRedo;
Step gCommitted;	// as of the last step
bool gChanged;	// since then
const size_t UNDO_STEPS = 200;
bool gOpenSave;
char gSavePath[1024];
int gResolution = 1;
bool gWholeScreen = true;	// the preview shows all of it, not only the part with the text
int gMenuRow;	// the highlighted row

const struct { int w, h; } gResolutions[] = { { 800, 600 }, { 1024, 768 }, { 1280, 720 }, { 1366, 768 },
	{ 1600, 900 }, { 1920, 1080 }, { 2560, 1440 } };
const int NUM_RESOLUTIONS = sizeof(gResolutions)/sizeof(gResolutions[0]);

// ---- The file ----

std::string
storePath(void)
{
	char path[1024];
	return GetHaumeaDataPath(path, sizeof(path), "client_screens.txt") ? path : "";
}

std::string
escaped(const std::string &s)
{
	std::string out;
	for(char c : s)
		switch(c){
		case '\\': out += "\\\\"; break;
		case '\n': out += "\\n"; break;
		case '\r': break;
		case '\t': out += "\\t"; break;
		default: out += c;
		}
	return out;
}

std::string
unescaped(const std::string &s)
{
	std::string out;
	for(size_t i = 0; i < s.size(); i++){
		if(s[i] != '\\' || i + 1 >= s.size()){
			out += s[i];
			continue;
		}
		char c = s[++i];
		out += c == 'n' ? '\n' : c == 't' ? '\t' : c;
	}
	return out;
}

// "screen <kind>" starts each one; its "key value" lines follow.
void
save(void)
{
	gDirty = false;
	gLastSave = ImGui::GetTime();
	std::string path = storePath();
	if(path.empty())
		return;
	std::string temporary = path + ".tmp";
	FILE *f = fopen(temporary.c_str(), "wb");
	if(f == nil)
		return;
	for(const Screen &s : gScreens){
		fprintf(f, "screen %s\nname %s\n", gKindKeys[s.kind], s.name.c_str());
		fprintf(f, "title %s\ntext %s\n", escaped(s.title).c_str(), escaped(s.text).c_str());
		fprintf(f, "style %d\nid %d\nbutton1 %s\nbutton2 %s\n", s.style, s.id,
			escaped(s.button[0]).c_str(), escaped(s.button[1]).c_str());
		fprintf(f, "columns %d\nplace %.4f %.4f %.4f %.4f\nheader1 %s\nheader2 %s\n", s.columns,
			s.x, s.y, s.width[0], s.width[1], escaped(s.header[0]).c_str(), escaped(s.header[1]).c_str());
		for(const MenuRow &r : s.rows)
			fprintf(f, "row %d %s\nrow2 %s\n", r.disabled ? 1 : 0, escaped(r.text[0]).c_str(), escaped(r.text[1]).c_str());
		fprintf(f, "gamestyle %d\nms %d\ncolour %08X\ndistance %.4f\n", s.gameStyle, s.ms, s.colour, s.distance);
	}
	bool written = fflush(f) == 0 && !ferror(f);
	written = fclose(f) == 0 && written;
	if(!written || !ReplaceFileWith(temporary.c_str(), path.c_str()))
		remove(temporary.c_str());
}

int clampInt(int v, int lo, int hi) { return std::max(lo, std::min(v, hi)); }

float
finite(float v, float otherwise)
{
	return v == v && fabsf(v) < 1.0e6f ? v : otherwise;
}

// Letters, digits and _ only, not starting with a digit: a part of Pawn names.
std::string
cleanName(const std::string &name)
{
	std::string out;
	for(char c : name)
		if(isalnum((unsigned char)c) || c == '_')
			out += c;
	if(out.empty() || isdigit((unsigned char)out[0]))
		out = "s" + out;
	return out.substr(0, NAME_LENGTH);
}

// A name no other of its kind has: it gets a number until it is free.
std::string
freeName(const std::string &wanted, int kind, int self)
{
	std::string base = cleanName(wanted), name = base;
	// Upper and lower case are the same here: the dialog IDs are in capitals.
	auto same = [](const std::string &a, const std::string &b){
		return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(),
			[](char x, char y){ return tolower((unsigned char)x) == tolower((unsigned char)y); });
	};
	for(int n = 2; ; n++){
		bool taken = false;
		for(int i = 0; i < (int)gScreens.size(); i++)
			if(i != self && gScreens[i].kind == kind && same(gScreens[i].name, name))
				taken = true;
		if(!taken)
			return name;
		std::string number = std::to_string(n);
		name = base.substr(0, NAME_LENGTH - number.size()) + number;
	}
}

void
load(void)
{
	gLoaded = true;
	std::string path = storePath();
	FILE *f = path.empty() ? nil : fopen(path.c_str(), "rb");
	if(f == nil)
		return;
	std::string all;
	char block[4096];
	size_t n;
	while((n = fread(block, 1, sizeof(block), f)) > 0)
		all.append(block, n);
	fclose(f);
	gScreens.clear();
	for(size_t at = 0; at < all.size(); ){
		size_t end = all.find('\n', at);
		if(end == std::string::npos)
			end = all.size();
		std::string line = all.substr(at, end - at);
		at = end + 1;
		if(!line.empty() && line.back() == '\r')
			line.pop_back();
		size_t space = line.find(' ');
		std::string key = line.substr(0, space), value = space == std::string::npos ? "" : line.substr(space + 1);
		if(key == "screen"){
			for(int k = 0; k < NUM_KINDS; k++)
				if(value == gKindKeys[k]){
					gScreens.push_back(Screen());
					gScreens.back().kind = k;
				}
			continue;
		}
		if(gScreens.empty())
			continue;
		Screen &s = gScreens.back();
		if(key == "name") s.name = freeName(value, s.kind, (int)gScreens.size() - 1);
		else if(key == "title") s.title = unescaped(value);
		else if(key == "text") s.text = unescaped(value);
		else if(key == "style") s.style = clampInt(atoi(value.c_str()), 0, NUM_DIALOG_STYLES - 1);
		else if(key == "id") s.id = clampInt(atoi(value.c_str()), 0, 32767);
		else if(key == "button1") s.button[0] = unescaped(value);
		else if(key == "button2") s.button[1] = unescaped(value);
		else if(key == "columns") s.columns = clampInt(atoi(value.c_str()), 1, 2);
		else if(key == "place"){
			float v[4] = { s.x, s.y, s.width[0], s.width[1] };
			sscanf(value.c_str(), "%f %f %f %f", &v[0], &v[1], &v[2], &v[3]);
			s.x = finite(v[0], 200.0f); s.y = finite(v[1], 100.0f);
			s.width[0] = finite(v[2], 150.0f); s.width[1] = finite(v[3], 100.0f);
		}else if(key == "header1") s.header[0] = unescaped(value);
		else if(key == "header2") s.header[1] = unescaped(value);
		else if(key == "row" && (int)s.rows.size() < MENU_ROWS){
			MenuRow r;
			r.disabled = value[0] == '1';
			r.text[0] = value.size() > 2 ? unescaped(value.substr(2)) : "";
			s.rows.push_back(r);
		}else if(key == "row2" && !s.rows.empty()) s.rows.back().text[1] = unescaped(value);
		else if(key == "gamestyle") s.gameStyle = clampInt(atoi(value.c_str()), 0, NUM_GAME_TEXTS - 1);
		else if(key == "ms") s.ms = std::max(1, atoi(value.c_str()));
		else if(key == "colour") s.colour = (unsigned int)strtoul(value.c_str(), nil, 16);
		else if(key == "distance") s.distance = std::max(0.0f, finite((float)atof(value.c_str()), 20.0f));
	}
	for(int i = 0; i < (int)gScreens.size(); i++)
		if(gScreens[i].name.empty())
			gScreens[i].name = freeName(gKindKeys[gScreens[i].kind], gScreens[i].kind, i);
	gSelected = gScreens.empty() ? -1 : 0;
	gCommitted = { gScreens, gSelected };
}

// ---- Undo ----

void
changed(void)
{
	gDirty = gChanged = true;
}

// What changed since the last step becomes one: a whole drag, a whole typed text.
void
commitStep(void)
{
	if(!gChanged)
		return;
	gChanged = false;
	gUndo.push_back(gCommitted);
	if(gUndo.size() > UNDO_STEPS)
		gUndo.erase(gUndo.begin());
	gRedo.clear();
	gCommitted = { gScreens, gSelected };
}

void
step(std::vector<Step> &from, std::vector<Step> &to)
{
	commitStep();
	if(from.empty())
		return;
	to.push_back({ gScreens, gSelected });
	gCommitted = from.back();
	from.pop_back();
	gScreens = gCommitted.screens;
	gSelected = std::min(gCommitted.selected, (int)gScreens.size() - 1);
	if(gSelected < 0 && !gScreens.empty())
		gSelected = 0;
	gMenuRow = 0;
	gDirty = true;
}

// ---- Text ----

bool
colourTag(const std::string &s, size_t i)
{
	if(i + 7 >= s.size() || s[i] != '{' || s[i + 7] != '}')
		return false;
	for(int k = 1; k <= 6; k++)
		if(!isxdigit((unsigned char)s[i + k]))
			return false;
	return true;
}

std::string
withoutTags(const std::string &s)
{
	std::string out;
	for(size_t i = 0; i < s.size(); i++){
		if(colourTag(s, i))
			i += 7;
		else
			out += s[i];
	}
	return out;
}

std::vector<std::string>
splitLines(const std::string &s)
{
	std::vector<std::string> out(1);
	for(char c : s){
		if(c == '\n') out.push_back("");
		else if(c != '\r') out.back() += c;
	}
	return out;
}

// The bytes the client gets: Windows-1252 has one for each of its characters.
int
clientLength(const std::string &utf8)
{
	return (int)EncodePawnFileText(utf8, GetPawnTextEncoding()).size();
}

// The client's interface font: Arial bold's letter widths.
ImFont*
clientFont(void)
{
	return gClientFont ? gClientFont : ImGui::GetFont();
}

// DT_EXPANDTABS: a tab goes to the next stop, eight average characters apart.
template<typename F> float
eachRun(const std::string &s, float size, F run)
{
	ImFont *font = clientFont();
	const float stop = font->CalcTextSizeA(size, FLT_MAX, 0.0f, "x").x * 8.0f;
	float x = 0.0f;
	unsigned int rgb = 0;
	bool tagged = false;
	std::string part;
	auto flush = [&](){
		if(part.empty())
			return;
		run(x, part, tagged, rgb);
		x += font->CalcTextSizeA(size, FLT_MAX, 0.0f, part.c_str()).x;
		part.clear();
	};
	for(size_t i = 0; i < s.size(); i++){
		if(colourTag(s, i)){
			flush();
			rgb = (unsigned int)strtoul(s.substr(i + 1, 6).c_str(), nil, 16);
			tagged = true;
			i += 7;
		}else if(s[i] == '\t'){
			flush();
			x = (floorf(x / stop) + 1.0f) * stop;
		}else
			part += s[i];
	}
	flush();
	return x;
}

float
textWidth(const std::string &s, float size)
{
	return ceilf(eachRun(s, size, [](float, const std::string&, bool, unsigned int){}));
}

// Where a preview is: the client's pixels, scaled to fit.
struct View {
	ImDrawList *dl;
	ImVec2 origin;
	float scale;
	ImVec2 at(float x, float y) const { return ImVec2(origin.x + x * scale, origin.y + y * scale); }
};

// One line, in its colour and those of its {RRGGBB}; shadow is the client's
// black copy one pixel to each side. Returns the RRGGBB it ends in, which the
// next line of the same text starts in.
unsigned int
drawLine(const View &v, float x, float y, float size, const std::string &s, unsigned int rgb, bool shadow, float clipRight = FLT_MAX)
{
	ImFont *font = clientFont();
	ImVec4 clip(-FLT_MAX, -FLT_MAX, clipRight == FLT_MAX ? FLT_MAX : v.at(clipRight, 0.0f).x, FLT_MAX);
	const ImVec4 *clipRect = clipRight == FLT_MAX ? nil : &clip;
	ImVec4 full = clip;
	if(clipRect){
		ImVec2 a = v.dl->GetClipRectMin(), b = v.dl->GetClipRectMax();
		full = ImVec4(a.x, a.y, std::min(b.x, clip.z), b.y);
		clipRect = &full;
	}
	eachRun(s, size, [&](float at, const std::string &part, bool tagged, unsigned int tag){
		if(tagged)
			rgb = tag;
		const char *b = part.c_str(), *e = b + part.size();
		if(shadow){
			static const int offsets[4][2] = { { 0, -1 }, { 0, 1 }, { -1, 0 }, { 1, 0 } };
			for(const int *o : offsets)
				v.dl->AddText(font, size * v.scale, v.at(x + at + o[0], y + o[1]), IM_COL32(0, 0, 0, 255), b, e, 0.0f, clipRect);
		}
		v.dl->AddText(font, size * v.scale, v.at(x + at, y), IM_COL32(rgb >> 16 & 0xFF, rgb >> 8 & 0xFF, rgb & 0xFF, 255),
			b, e, 0.0f, clipRect);
	});
	// A tag after the last letter counts for the next line too.
	for(size_t i = 0; i < s.size(); i++)
		if(colourTag(s, i))
			rgb = (unsigned int)strtoul(s.substr(i + 1, 6).c_str(), nil, 16);
	return rgb;
}

// ---- Dialogs ----

// CDialog::Show (samp.dll 0.3.7-R5): sizes in the player's pixels.
const float DIALOG_BUTTON_W = 100.0f, DIALOG_BUTTON_H = 30.0f;
const float DIALOG_FONT0 = 20.0f, DIALOG_FONT1 = 18.0f;	// FontGetDialogHeight, and two less

struct DialogRow { std::vector<std::string> cells; };
struct DialogLayout {
	float width, height, caption;
	float listTop, listHeight, headerHeight;
	std::vector<DialogRow> rows;
	std::vector<std::string> header;
	std::vector<float> columnWidths;	// of the first three, where the next starts
	float bodySize;
};

// The chat's size on this screen (FontGetHeight); the dialog's body is in the
// small one, two less.
float
chatFontSize(int width)
{
	return width < 1024 ? 14.0f : width < 1400 ? 16.0f : width < 1600 ? 18.0f : 20.0f;
}

// CDialog::CopyColumn: tabs before a cell are skipped, so an empty cell
// disappears and the next ones move into its place.
std::vector<std::string>
splitCells(const std::string &line)
{
	std::vector<std::string> out;
	size_t i = 0;
	do{
		while(i < line.size() && line[i] == '\t')
			i++;
		size_t end = std::min(line.find('\t', i), line.size());
		out.push_back(line.substr(i, end - i));
		i = end;
	}while(i < line.size());
	return out;
}

DialogLayout
layoutDialog(const Screen &s, int screenWidth)
{
	DialogLayout l = {};
	l.bodySize = chatFontSize(screenWidth) - 2.0f;
	l.caption = s.title.empty() ? 0.0f : chatFontSize(screenWidth) + 4.0f;
	std::vector<std::string> lines = splitLines(s.text);
	if(s.style == DS_MSGBOX || s.style == DS_INPUT || s.style == DS_PASSWORD){
		float w = 0.0f;
		for(const std::string &line : lines)
			w = std::max(w, textWidth(line, l.bodySize));
		float h = lines.size() * l.bodySize;
		l.width = w + 40.0f;
		l.height = h + l.caption + DIALOG_BUTTON_H + 25.0f;
		if(s.style != DS_MSGBOX)
			l.height += floorf(DIALOG_FONT1 * 1.6f + 14.0f);
	}else{
		float contentW = 0.0f, contentH = 0.0f;
		std::vector<float> widths(4, 0.0f);
		bool table = s.style != DS_LIST;
		size_t first = 0;
		if(table){
			// The first line names the columns or, without headers, counts them.
			l.header = splitCells(lines[0]);
			if(l.header.size() > 4)
				l.header.resize(4);
			for(size_t c = 0; c < l.header.size(); c++)
				widths[c] = std::max(widths[c], textWidth(l.header[c], DIALOG_FONT1));
			first = s.style == DS_TABLIST_HEADERS ? 1 : 0;
		}
		for(size_t i = first; i < lines.size(); i++){
			if(lines[i].empty())	// left out: it takes no row and no listitem
				continue;
			DialogRow row;
			if(table){
				row.cells = splitCells(lines[i]);
				if(row.cells.size() > l.header.size())
					row.cells.resize(l.header.size());
				for(size_t c = 0; c < row.cells.size(); c++)
					widths[c] = std::max(widths[c], textWidth(row.cells[c], DIALOG_FONT1));
			}else{
				row.cells.push_back(lines[i]);
				contentW = std::max(contentW, textWidth(lines[i], DIALOG_FONT1));
			}
			l.rows.push_back(row);
			contentH += DIALOG_FONT1;
		}
		if(table){
			contentW = widths[0] + widths[1] + widths[2] + widths[3] + 80.0f;
			for(int c = 0; c < 3; c++)
				l.columnWidths.push_back(widths[c] + 20.0f);
		}else
			contentW += 20.0f;
		l.width = contentW + 40.0f;
		if(l.width < 400.0f){
			l.width = 400.0f;
			// The spare width is shared between the columns after the first.
			int columns = (int)l.header.size() - 1;
			for(int c = 0; table && c < columns && c < 3; c++)
				l.columnWidths[c] += floorf((360.0f - contentW) / columns);
		}
		if(!table && l.width > 800.0f)
			l.width = 800.0f;
		l.listHeight = std::min(400.0f, std::max(200.0f, contentH + 12.0f));
		l.headerHeight = s.style == DS_TABLIST_HEADERS ? l.bodySize : 0.0f;
		l.listTop = l.headerHeight + 5.0f;
		l.height = DIALOG_BUTTON_H + l.caption + l.listHeight + l.headerHeight + 15.0f;
	}
	l.width = std::max(l.width, DIALOG_BUTTON_W * 2.0f + 30.0f);
	return l;
}

void
drawDialogButton(const View &v, float x, float y, const std::string &text)
{
	v.dl->AddRectFilled(v.at(x, y), v.at(x + DIALOG_BUTTON_W, y + DIALOG_BUTTON_H), IM_COL32(24, 24, 24, 235), 4.0f * v.scale);
	v.dl->AddRect(v.at(x, y), v.at(x + DIALOG_BUTTON_W, y + DIALOG_BUTTON_H), IM_COL32(150, 150, 150, 200), 4.0f * v.scale);
	drawLine(v, x + floorf((DIALOG_BUTTON_W - textWidth(text, DIALOG_FONT0)) * 0.5f), y + 5.0f, DIALOG_FONT0, text, 0xC8C8C8, false);
}

void
drawDialog(const View &v, const Screen &s, int screenW, int screenH)
{
	if(s.title.empty() || s.text.empty())
		return;	// the client shows neither (ScrShowDialog)
	DialogLayout l = layoutDialog(s, screenW);
	float x = floorf(screenW * 0.5f) - floorf(l.width * 0.5f), y = floorf(screenH * 0.5f) - floorf(l.height * 0.5f);
	v.dl->AddRectFilled(v.at(x, y), v.at(x + l.width, y + l.height), IM_COL32(5, 5, 5, 220));
	v.dl->AddRectFilled(v.at(x, y), v.at(x + l.width, y + l.caption), IM_COL32(10, 10, 10, 200));
	drawLine(v, x + 5.0f, y + floorf((l.caption - DIALOG_FONT1) * 0.5f), DIALOG_FONT1, s.title, 0xD2D2D2, false, x + l.width);
	float top = y + l.caption, content = l.height - l.caption;
	if(l.listHeight == 0.0f){
		unsigned int rgb = 0xA9C4E4;
		float ty = top + 5.0f;
		for(const std::string &line : splitLines(s.text)){
			rgb = drawLine(v, x + 20.0f, ty, l.bodySize, line, rgb, true);
			ty += l.bodySize;
		}
		if(s.style != DS_MSGBOX){
			float iy = top + content - floorf(DIALOG_FONT0 * 1.5f) - DIALOG_BUTTON_H - 24.0f;
			float ih = 14.0f + floorf(DIALOG_FONT0 * 1.5f);
			v.dl->AddRectFilled(v.at(x + 5.0f, iy), v.at(x + l.width - 5.0f, iy + ih), IM_COL32(5, 5, 5, 240));
			v.dl->AddRect(v.at(x + 5.0f, iy), v.at(x + l.width - 5.0f, iy + ih), IM_COL32(150, 150, 150, 200));
			drawLine(v, x + 16.0f, iy + 12.0f, DIALOG_FONT0, s.style == DS_PASSWORD ? "*****" : "|", 0xFFFFFF, false);
		}
	}else{
		float lx = x + 5.0f, ly = top + l.listTop, lw = l.width - 10.0f;
		if(l.headerHeight > 0.0f){
			float hx = x + 16.0f;
			for(size_t c = 0; c < l.header.size(); c++){
				drawLine(v, hx, top + 3.0f, l.bodySize, l.header[c], 0xA9C4E4, true);
				if(c < l.columnWidths.size())
					hx += l.columnWidths[c];
			}
		}
		v.dl->AddRectFilled(v.at(lx, ly), v.at(lx + lw, ly + l.listHeight), IM_COL32(20, 20, 20, 200));
		v.dl->AddRect(v.at(lx, ly), v.at(lx + lw, ly + l.listHeight), IM_COL32(110, 110, 110, 200));
		int shown = (int)((l.listHeight - 12.0f) / DIALOG_FONT1);
		float right = lx + lw - 16.0f;
		for(int i = 0; i < (int)l.rows.size() && i < shown; i++){
			float ry = ly + 6.0f + i * DIALOG_FONT1;
			if(i == 0)	// Show selects the first
				v.dl->AddRectFilled(v.at(lx + 6.0f, ry), v.at(right - 6.0f, ry + DIALOG_FONT1), IM_COL32(185, 34, 40, 255));
			float cx = lx + 11.0f;
			for(size_t c = 0; c < l.rows[i].cells.size(); c++){
				drawLine(v, cx, ry, DIALOG_FONT1, l.rows[i].cells[c], 0xFFFFFF, false, right - 5.0f);
				if(c < l.columnWidths.size())
					cx += l.columnWidths[c];
			}
		}
		v.dl->AddRectFilled(v.at(right, ly), v.at(lx + lw, ly + l.listHeight), IM_COL32(60, 60, 60, 160));
		if((int)l.rows.size() > shown)
			v.dl->AddRectFilled(v.at(right + 2.0f, ly + 18.0f), v.at(lx + lw - 2.0f,
				ly + 18.0f + (l.listHeight - 36.0f) * shown / l.rows.size()), IM_COL32(185, 34, 40, 255));
	}
	float by = top + content - DIALOG_BUTTON_H - 5.0f;
	if(!s.button[1].empty()){
		drawDialogButton(v, x + floorf(l.width * 0.5f) - DIALOG_BUTTON_W - 10.0f, by, s.button[0]);
		drawDialogButton(v, x + floorf(l.width * 0.5f) + 10.0f, by, s.button[1]);
	}else
		drawDialogButton(v, x + floorf(l.width * 0.5f) - DIALOG_BUTTON_W * 0.5f, by, s.button[0]);
}

// ---- Menus and game text, in the game's own fonts ----

TextDraw
gameText(const std::string &text, float x, float y, int font, float sx, float sy, int alignment, unsigned int colour,
	int outline, int shadow)
{
	TextDraw td;
	InitTextDraw(&td);
	td.text = text;
	td.x = x; td.y = y;
	td.font = font;
	td.letterX = sx; td.letterY = sy * 2.0f;	// a textdraw's height is halved
	td.alignment = alignment;
	td.sizeX = alignment == 3 ? 0.0f : 640.0f;
	td.sizeY = 640.0f;
	td.colour = colour;
	td.backgroundColour = 0x000000FF;
	td.outline = outline; td.shadow = shadow;
	td.proportional = true;
	td.useBox = false;
	return td;
}

// CMenuSystem::DisplayStandardMenu (0x580E00) and SA-MP's CMenu::Show, which
// gives the second column the first one's width.
void
drawMenu(const View &v, const Screen &s, float sx, float sy)
{
	int rows = (int)s.rows.size();
	bool headers = false;
	for(int c = 0; c < s.columns; c++)
		headers = headers || !s.header[c].empty();
	float column = floorf(s.width[0]);
	float w = column * s.columns + 20.0f, h = (headers ? 70.0f : 50.0f) + rows * 16.0f;
	auto at = [&](float x, float y){ return ImVec2(v.origin.x + x * sx, v.origin.y + y * sy); };
	v.dl->AddRectFilled(at(s.x, s.y), at(s.x + w, s.y + h), IM_COL32(0, 0, 0, 190));
	auto draw = [&](const TextDraw &td){ DrawGameFontText(v.dl, v.origin.x, v.origin.y, sx, sy, td); };
	if(!s.title.empty())
		draw(gameText(s.title, s.x + 10.0f, s.y - 16.0f, TD_FONT_BECKETT, 1.0f, 1.4f, 1, 0xE1E1E1FF, 2, 0));
	for(int c = 0; c < s.columns; c++){
		float x = s.x + 10.0f + c * column;
		if(!s.header[c].empty())
			draw(gameText(s.header[c], x, s.y + 20.0f, TD_FONT_AHARONI, 0.52f, 1.0f, 1, 0xE1E1E1FF, 0, 2));
		for(int r = 0; r < rows; r++){
			const std::string &text = s.rows[r].text[c];
			if(text.empty())
				continue;
			unsigned int colour = s.rows[r].disabled ? 0x969696FF : r == gMenuRow ? 0xACCBF1FF : 0x4A5A6BFF;
			TextDraw td = gameText(text, x, s.y + (headers ? 40.0f : 20.0f) + r * 16.0f, TD_FONT_AHARONI, 0.52f, 1.0f, 1, colour, 0, 2);
			// Text wider than its column is narrowed until it fits.
			while(td.letterX > 0.07f && MeasureGameFontText(td, nil) > column)
				td.letterX -= 0.05f;
			draw(td);
		}
	}
}

// The game's own seven (CHud::DrawSuccessFailedMessage and the ones after it).
// "bottom": y is where the last line ends.
struct GameTextStyle { float x, y; bool bottom; int font; float sx, sy; int alignment; float wrap; unsigned int colour;
	int outline, shadow; bool proportional; };
const GameTextStyle gGameTextStyles[NUM_NATIVE_TEXTS] = {
	{ 320.0f, 214.0f, false, TD_FONT_PRICEDOWN, 1.3f, 1.8f, 2, 590.0f, 0x906210FF, 2, 0, true },
	{ 620.0f, 333.0f, true, TD_FONT_PRICEDOWN, 1.0f, 1.3f, 3, 0.0f, 0x906210FF, 2, 0, true },
	{ 320.0f, 194.0f, true, TD_FONT_BECKETT, 2.1f, 2.1f, 2, 640.0f, 0xE1E1E1FF, 3, 0, true },
	{ 320.0f, 155.0f, false, TD_FONT_BANK_GOTHIC, 0.6f, 1.35f, 2, 500.0f, 0x906210FF, 2, 0, true },
	{ 320.0f, 140.0f, true, TD_FONT_BANK_GOTHIC, 0.6f, 1.35f, 2, 350.0f, 0x906210FF, 2, 0, true },
	{ 320.0f, 217.0f, false, TD_FONT_BANK_GOTHIC, 0.6f, 1.35f, 2, 500.0f, 0xE1E1E1FF, 2, 0, true },
	{ 320.0f, 60.0f, false, TD_FONT_PRICEDOWN, 1.0f, 1.8f, 2, 500.0f, 0xACCBF1FF, 2, 0, true },
};
// 7 to 17 are GameText+'s textdraws (gs_StyleList in gametext_plus.inc 1.3.0,
// https://github.com/itsneufox/GameText-Plus, MIT).
const struct { float x, y, letterX, letterY, sizeX, sizeY; unsigned int colour, background, box; int shadow, outline,
	alignment, font; bool proportional; } gGameTextPlus[NUM_GAME_TEXTS - NUM_NATIVE_TEXTS] = {
	{ 608.0f, 344.0f, 1.0f, 3.0f, 10.0f, 200.0f, 0x36682CFF, 0x000000AA, 0x00000000, 0, 2, 3, 2, true },	// 7 Vehicle Name
	{ 608.0f, 385.8f, 1.2f, 3.8f, 10.0f, 200.0f, 0xACCBF1FF, 0x000000AA, 0x00000000, 0, 2, 3, 0, true },	// 8 Location Name
	{ 320.0f, 22.0f, 0.6f, 1.8f, 200.0f, 620.0f, 0x906210FF, 0x000000AA, 0x00000000, 0, 1, 2, 2, true },	// 9 Radio Station Name
	{ 320.0f, 22.0f, 0.6f, 1.8f, 200.0f, 620.0f, 0x969696FF, 0x000000AA, 0x00000000, 0, 1, 2, 2, true },	// 10 Radio Station Name While Switching
	{ 608.0f, 77.0f, 0.55f, 2.2f, 10.0f, 200.0f, 0x36682CFF, 0x000000AA, 0x00000000, 0, 2, 3, 3, false },	// 11 Positive Money
	{ 608.0f, 77.0f, 0.55f, 2.2f, 10.0f, 200.0f, 0xB4191DFF, 0x000000AA, 0x00000000, 0, 2, 3, 3, false },	// 12 Negative Money
	{ 380.0f, 341.15f, 0.58f, 2.42f, 40.0f, 460.0f, 0xE1E1E1FF, 0x000000AA, 0x00000000, 2, 0, 2, 1, true },	// 13 Stunt Bonus
	{ 608.0f, 22.0f, 0.55f, 2.2f, 400.0f, 20.0f, 0xE1E1E1FF, 0x000000AA, 0x00000000, 0, 2, 3, 3, false },	// 14 In-Game Clock
	{ 34.0f, 28.0f, 0.52f, 2.2f, 230.5f, 200.0f, 0xFFFFFF96, 0x00000000, 0x00000080, 0, 0, 1, 1, true },	// 15 Notification Popup
	{ 28.0f, 150.0f, 0.42f, 1.8f, 190.0f, 200.0f, 0xFFFFFF96, 0x00000000, 0x00000080, 0, 0, 1, 1, true },	// 16 Lower Notification
	{ 320.0f, 368.1f, 0.58f, 2.38f, 40.0f, 460.0f, 0xE1E1E1FF, 0x000000AA, 0x00000000, 2, 0, 2, 1, true },	// 17 Subtitles
};
const char *const gGameTextNames[NUM_GAME_TEXTS] = { N_("Middle, gold"), N_("Bottom right, gold"), N_("Wasted, white"),
	N_("Small, gold"), N_("Small and higher, gold"), N_("Small, white (slides in)"), N_("Top, light blue"),
	// GameText+
	N_("Vehicle Name"), N_("Location Name"), N_("Radio Station Name"), N_("Radio Station Name While Switching"), N_("Positive Money"), N_("Negative Money"), N_("Stunt Bonus"), N_("In-Game Clock"), N_("Notification Popup"), N_("Lower Notification"), N_("Subtitles") };

void
drawGameText(const View &v, const Screen &s, float sx, float sy)
{
	if(s.gameStyle >= NUM_NATIVE_TEXTS){
		const auto &p = gGameTextPlus[s.gameStyle - NUM_NATIVE_TEXTS];
		TextDraw td;
		InitTextDraw(&td);
		td.text = s.text;
		td.x = p.x; td.y = p.y;
		td.letterX = p.letterX; td.letterY = p.letterY;
		td.sizeX = p.sizeX; td.sizeY = p.sizeY;
		td.colour = p.colour;
		td.backgroundColour = p.background;
		td.boxColour = p.box;
		td.shadow = p.shadow; td.outline = p.outline;
		td.alignment = p.alignment;
		td.font = p.font;
		td.proportional = p.proportional;
		td.useBox = true;
		DrawGameFontText(v.dl, v.origin.x, v.origin.y, sx, sy, td);
		return;
	}
	const GameTextStyle &g = gGameTextStyles[s.gameStyle];
	TextDraw td = gameText(s.text, g.x, g.y, g.font, g.sx, g.sy, g.alignment, g.colour, g.outline, g.shadow);
	td.proportional = g.proportional;
	if(g.alignment == 2) td.sizeY = g.wrap;
	else td.sizeX = g.wrap;
	int lines = 1;
	MeasureGameFontText(td, &lines);
	if(g.bottom)
		td.y -= lines * 18.0f * g.sy;
	else if(s.gameStyle == 0 && lines > 1)
		td.y -= 15.0f;	// DrawSuccessFailedMessage
	DrawGameFontText(v.dl, v.origin.x, v.origin.y, sx, sy, td);
}

// ---- Chat ----

void
drawChat(const View &v, const Screen &s, int screenW)
{
	float size = chatFontSize(screenW), y = 10.0f;
	for(const std::string &line : splitLines(s.text)){
		if(!line.empty())
			drawLine(v, 45.0f, y, size, line, s.colour >> 8, true);
		y += size;
	}
}

// FormatChatBubbleText(text, 36, 12): 36 characters a line, tags counted; a
// word that starts more than 12 before the end is cut.
std::vector<std::string>
bubbleLines(const std::string &utf8)
{
	std::string text = Utf8ToCp1252(utf8);
	int remaining = (int)text.size(), breakAt = 36, start = 0;
	while(remaining > 36){
		int space = 36;
		while(space && (start + space >= (int)text.size() || text[start + space] != ' '))
			--space;
		if(breakAt - start - space > 12){
			breakAt = std::min(breakAt, (int)text.size());
			text.insert(breakAt, 1, '\n');
			start = breakAt + 1;
			remaining -= 36;
			breakAt += 37;
		}else{
			start += space;
			text[start] = '\n';
			remaining -= space;
			breakAt = start + 36;
		}
	}
	return splitLines(Cp1252ToUtf8(text));
}

void
drawBubble(const View &v, const Screen &s, int screenW, int screenH)
{
	float size = chatFontSize(screenW) - 2.0f, cx = screenW * 0.5f, head = screenH * 0.5f;
	std::vector<std::string> lines = bubbleLines(s.text);
	float y = head - 24.0f - lines.size() * size;
	unsigned int rgb = s.colour >> 8;
	for(const std::string &line : lines){
		rgb = drawLine(v, floorf(cx - textWidth(line, size) * 0.5f), y, size, line, rgb, true);
		y += size;
	}
	// A player under it, for the place only.
	ImU32 body = IM_COL32(120, 130, 145, 255);
	v.dl->AddCircleFilled(v.at(cx, head), 14.0f * v.scale, body);
	v.dl->AddRectFilled(v.at(cx - 22.0f, head + 16.0f), v.at(cx + 22.0f, head + 90.0f), body, 10.0f * v.scale);
}

// ---- What would go wrong in game ----

std::string
format(const char *fmt, ...)
{
	char out[512];
	va_list args;
	va_start(args, fmt);
	vsnprintf(out, sizeof(out), fmt, args);
	va_end(args);
	return out;
}

std::vector<std::string>
problems(const Screen &s)
{
	std::vector<std::string> out;
	auto lacks = [&](const std::string &text){
		if(GetPawnTextEncoding() == PAWN_TEXT_CP1252 && !Cp1252CanEncode(text))
			out.push_back(format(_("The game's font has no %s."), Cp1252Unencodable(text).c_str()));
	};
	lacks(s.title + s.text + s.button[0] + s.button[1]);
	switch(s.kind){
	case DIALOG:{
		if(s.title.empty()) out.push_back(_("Without a title the client doesn't show the dialog."));
		if(s.text.empty()) out.push_back(_("Without text the client doesn't show the dialog."));
		if(s.button[0].empty()) out.push_back(_("The first button has no text."));
		if(clientLength(s.title) > 64) out.push_back(format(_("The title is %d characters; the client keeps 64."), clientLength(s.title)));
		if(clientLength(s.text) > 4095) out.push_back(format(_("The text is %d characters; the client reads 4095."), clientLength(s.text)));
		if(s.style != DS_LIST && s.style != DS_TABLIST && s.style != DS_TABLIST_HEADERS)
			break;
		std::vector<std::string> lines = splitLines(s.text);
		bool table = s.style != DS_LIST;
		size_t columns = table ? splitCells(lines[0]).size() : 1;
		if(columns > 4) out.push_back(format(_("The first line has %d columns; the client shows 4."), (int)columns));
		for(size_t i = 0; i < lines.size(); i++){
			int n = (int)i + 1;
			if(lines[i].empty()){
				if(i + 1 < lines.size())
					out.push_back(format(_("Line %d is empty: the list leaves it out, and it has no listitem."), n));
				continue;
			}
			// 0.3.DL measures a line in 129 bytes (GetTextWidth) and 0.3.7 in 256.
			if(clientLength(lines[i]) > 256) out.push_back(format(_("Line %d is longer than 256 characters: the rest becomes another row."), n));
			else if(!table && clientLength(lines[i]) > 128)
				out.push_back(format(_("Line %d is longer than 128 characters, which can crash the 0.3.DL client."), n));
			if(!table)
				continue;
			if(lines[i][0] == '\t' || lines[i].find("\t\t") != std::string::npos)
				out.push_back(format(_("Line %d has an empty cell: the client skips it and the next cells move left. Put a space in it."), n));
			for(const std::string &cell : splitCells(lines[i]))
				if(clientLength(cell) > 128)
					out.push_back(format(_("Line %d has a cell longer than 128 characters."), n));
		}
		if(s.style == DS_TABLIST_HEADERS && lines.size() < 2)
			out.push_back(_("The first line is the headers: the list has no rows yet."));
		break;
	}
	case MENU:{
		if(s.rows.empty()) out.push_back(_("The menu has no rows."));
		auto tooLong = [&](const std::string &t, const char *what){
			if(clientLength(t) > MENU_TEXT)
				out.push_back(format(_("%s is %d characters; a menu keeps %d."), what, clientLength(t), MENU_TEXT));
			if(std::count(t.begin(), t.end(), '~') % 2)
				out.push_back(format(_("%s has a ~ without its pair, which can crash the game."), what));
		};
		tooLong(s.title, _("The title"));
		for(int c = 0; c < s.columns; c++){
			lacks(s.header[c]);
			tooLong(s.header[c], _("A column header"));
			for(int r = 0; r < (int)s.rows.size(); r++){
				lacks(s.rows[r].text[c]);
				tooLong(s.rows[r].text[c], format(_("Row %d"), r + 1).c_str());
				if(c == 0 && s.rows[r].text[0].empty())
					out.push_back(format(_("Row %d has no text."), r + 1));
			}
		}
		if(s.columns == 2 && s.width[0] != s.width[1])
			out.push_back(_("The client gives both columns the first one's width."));
		break;
	}
	case GAMETEXT:
		if(s.text.empty()) out.push_back(_("There is no text to show."));
		if(s.gameStyle >= NUM_NATIVE_TEXTS){
			if(clientLength(s.text) > 255) out.push_back(format(_("The text is %d characters; GameText+ keeps 255."), clientLength(s.text)));
		}else if(clientLength(s.text) > 200) out.push_back(format(_("The text is %d characters; the client shows none over 200."), clientLength(s.text)));
		if(std::count(s.text.begin(), s.text.end(), '~') % 2)
			out.push_back(_("A ~ has no pair, which can crash the game."));
		break;
	case CHAT:{
		int n = 0;
		for(const std::string &line : splitLines(s.text)){
			n++;
			if(clientLength(line) > 144)
				out.push_back(format(_("Message %d is %d characters; over 144 it isn't sent."), n, clientLength(line)));
		}
		if(s.text.empty()) out.push_back(_("There is no text to show."));
		break;
	}
	case BUBBLE:
		if(s.text.empty()) out.push_back(_("There is no text to show."));
		if(clientLength(s.text) > 144) out.push_back(format(_("The text is %d characters; the client shows none over 144."), clientLength(s.text)));
		break;
	}
	return out;
}

// ---- Pawn ----

std::string
quoted(const std::string &s)
{
	std::string out = "\"";
	for(char c : s)
		switch(c){
		case '\\': out += "\\\\"; break;
		case '"': out += "\\\""; break;
		case '\n': out += "\\n"; break;
		case '\r': break;
		case '\t': out += "\\t"; break;
		default: if((unsigned char)c >= 32) out += c;
		}
	return out + "\"";
}

// The text in pieces a line of code holds: after each line break, and within a
// long line where no character and no colour tag is cut.
std::vector<std::string>
pieces(const std::string &s)
{
	std::vector<std::string> out(1);
	for(size_t i = 0; i < s.size(); i++){
		if(s[i] == '\r')
			continue;
		if(out.back().size() >= 160 && ((unsigned char)s[i] & 0xC0) != 0x80)
			out.push_back("");
		if(colourTag(s, i)){
			out.back() += s.substr(i, 8);
			i += 7;
			continue;
		}
		out.back() += s[i];
		if(s[i] == '\n' && i + 1 < s.size())
			out.push_back("");
	}
	return out;
}

std::string
buildCode(const Screen &s)
{
	std::string out;
	const char *n = s.name.c_str();
	auto add = [&out](const char *fmt, auto... args){
		int size = snprintf(nullptr, 0, fmt, args...);
		std::string line(size + 1, '\0');
		snprintf(&line[0], line.size(), fmt, args...);
		out.append(line, 0, size);
	};
	switch(s.kind){
	case DIALOG:{
		std::string upper = s.name;
		for(char &c : upper) c = (char)toupper((unsigned char)c);
		add("#define DIALOG_ID_%s (%d)\n\n", upper.c_str(), s.id);
		add("stock Dialog_%s_Show(playerid)\n{\n", n);
		std::vector<std::string> parts = pieces(s.text);
		std::string body = quoted(s.text);
		if(parts.size() > 1){
			add("\tstatic text[%d];\n\ttext[0] = '\\0';\n", clientLength(s.text) + 1);
			for(const std::string &p : parts)
				add("\tstrcat(text, %s, sizeof(text));\n", quoted(p).c_str());
			body = "text";
		}
		add("\treturn ShowPlayerDialog(playerid, DIALOG_ID_%s, %s, %s, %s, %s, %s);\n}\n\n", upper.c_str(), gDialogStyles[s.style],
			quoted(s.title).c_str(), body.c_str(), quoted(s.button[0]).c_str(), quoted(s.button[1]).c_str());
		add("// In OnDialogResponse:\n//\tif(dialogid == DIALOG_ID_%s)\n//\t\treturn Dialog_%s_Reply(playerid, response, listitem, inputtext);\n",
			upper.c_str(), n);
		add("stock Dialog_%s_Reply(playerid, response, listitem, const inputtext[])\n{\n", n);
		add("\t#pragma unused playerid, listitem, inputtext\n");
		add("\tif(!response)\n\t\treturn 1;\t// %s, or Esc\n", s.button[1].empty() ? "closed" : quoted(s.button[1]).c_str());
		if(s.style == DS_LIST || s.style == DS_TABLIST || s.style == DS_TABLIST_HEADERS){
			add("\tswitch(listitem)\n\t{\n");
			std::vector<std::string> lines = splitLines(s.text);
			int item = 0;
			for(size_t i = s.style == DS_TABLIST_HEADERS ? 1 : 0; i < lines.size(); i++){
				if(lines[i].empty())
					continue;
				std::string label = s.style == DS_LIST ? lines[i] : splitCells(lines[i])[0];
				label = withoutTags(label);
				// A comment that ends in a backslash would go on into the next line.
				while(!label.empty() && (label.back() == '\\' || label.back() == ' '))
					label.pop_back();
				for(char &c : label)
					if((unsigned char)c < 32) c = ' ';
				add("\t\tcase %d:\t// %s\n\t\t{\n\t\t}\n", item++, label.c_str());
			}
			if(item == 0)
				add("\t\tdefault:\n\t\t{\n\t\t}\n");
			add("\t}\n");
		}
		add("\treturn 1;\n}\n");
		break;
	}
	case MENU:{
		int column2 = 0;
		for(int r = 0; r < (int)s.rows.size(); r++)
			if(!s.rows[r].text[1].empty())
				column2 = r + 1;
		add("static Menu:Menu_%s;\n\n", n);
		add("// Once, in OnGameModeInit.\nstock Menu_%s_Create()\n{\n", n);
		add("\tMenu_%s = CreateMenu(%s, %d, %.4f, %.4f, %.4f, %.4f);\n", n, quoted(s.title).c_str(), s.columns,
			s.x, s.y, s.width[0], s.columns == 2 ? s.width[0] : 0.0f);
		for(int c = 0; c < s.columns; c++){
			if(!s.header[c].empty())
				add("\tSetMenuColumnHeader(Menu_%s, %d, %s);\n", n, c, quoted(s.header[c]).c_str());
			// A column's items go one under the other: an empty one keeps its row with a space.
			int rows = c == 0 ? (int)s.rows.size() : column2;
			for(int r = 0; r < rows; r++)
				add("\tAddMenuItem(Menu_%s, %d, %s);\n", n, c, s.rows[r].text[c].empty() ? "\" \"" : quoted(s.rows[r].text[c]).c_str());
		}
		for(int r = 0; r < (int)s.rows.size(); r++)
			if(s.rows[r].disabled)
				add("\tDisableMenuRow(Menu_%s, %d);\n", n, r);
		add("}\n\n");
		add("// The row a player picks comes in OnPlayerSelectedMenuRow, for\n// GetPlayerMenu(playerid) == Menu_%s; leaving it, in OnPlayerExitedMenu.\n"
			"stock Menu_%s_Show(playerid)\n{\n\tTogglePlayerControllable(playerid, false);\n\treturn ShowMenuForPlayer(Menu_%s, playerid);\n}\n\n", n, n, n);
		add("stock Menu_%s_Hide(playerid)\n{\n\tTogglePlayerControllable(playerid, true);\n\treturn HideMenuForPlayer(Menu_%s, playerid);\n}\n", n, n);
		break;
	}
	case GAMETEXT:{
		std::string text = s.text;
		// A line break is ~n~ in game text.
		for(size_t at; (at = text.find('\n')) != std::string::npos; )
			text.replace(at, 1, "~n~");
		if(s.gameStyle >= NUM_NATIVE_TEXTS)
			add("#if !defined _INC_gametext_plus\n\t#error Style %d is GameText+'s: put #include <gametext_plus> at the top of the gamemode.\n#endif\n", s.gameStyle);
		add("stock Text_%s_Show(playerid)\n\treturn GameTextForPlayer(playerid, %s, %d, %d);\n", n, quoted(text).c_str(), s.ms, s.gameStyle);
		break;
	}
	case CHAT:
		add("stock Chat_%s_Send(playerid)\n{\n", n);
		for(const std::string &line : splitLines(s.text))
			add("\tSendClientMessage(playerid, 0x%08X, %s);\n", s.colour, line.empty() ? "\" \"" : quoted(line).c_str());
		add("\treturn 1;\n}\n");
		break;
	case BUBBLE:{
		add("// Over the player's head, for the others: a player doesn't see their own.\n");
		add("stock Bubble_%s_Show(playerid)\n\treturn SetPlayerChatBubble(playerid, %s, 0x%08X, %.4f, %d);\n", n,
			quoted(s.text).c_str(), s.colour, s.distance, s.ms);
		break;
	}
	}
	return out;
}

std::string
buildFile(bool all)
{
	std::string out = "// Made with Haumea Studio (Client Screens).\n";
	for(int i = 0; i < (int)gScreens.size(); i++)
		if(all || i == gSelected)
			out += "\n" + buildCode(gScreens[i]);
	return out;
}

// ---- The window ----

int
growText(ImGuiInputTextCallbackData *data)
{
	if(data->EventFlag == ImGuiInputTextFlags_CallbackResize){
		std::string *s = (std::string*)data->UserData;
		s->resize(data->BufTextLen);
		data->Buf = &(*s)[0];
	}
	return 0;
}

bool
textField(const char *label, std::string &s, ImGuiInputTextFlags flags = 0)
{
	s.reserve(64);
	return ImGui::InputText(label, &s[0], s.capacity() + 1, flags | ImGuiInputTextFlags_CallbackResize, growText, &s);
}

bool
textArea(const char *label, std::string &s, float lines, ImGuiInputTextFlags flags = 0)
{
	s.reserve(256);
	return ImGui::InputTextMultiline(label, &s[0], s.capacity() + 1, ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * lines),
		flags | ImGuiInputTextFlags_CallbackResize, growText, &s);
}

bool
colourField(const char *label, unsigned int *rgba)
{
	float c[4];
	for(int i = 0; i < 4; i++)
		c[i] = (*rgba >> (24 - 8*i) & 0xFF) / 255.0f;
	if(!ImGui::ColorEdit4(label, c, ImGuiColorEditFlags_NoAlpha))
		return false;
	unsigned int out = 0;
	for(int i = 0; i < 4; i++)
		out = out << 8 | (unsigned int)(std::min(1.0f, std::max(0.0f, c[i])) * 255.0f + 0.5f);
	*rgba = out;
	return true;
}

void
addScreen(int kind)
{
	Screen s;
	s.kind = kind;
	s.name = freeName(gKindKeys[kind], kind, -1);
	switch(kind){
	case DIALOG:
		s.title = "Title";
		s.text = "Write the text here.";
		s.button[0] = "OK";
		s.button[1] = "Cancel";
		for(const Screen &other : gScreens)
			if(other.kind == DIALOG)
				s.id = std::min(32767, std::max(s.id, other.id + 1));
		break;
	case MENU:
		s.title = "Menu";
		s.rows.resize(3);
		for(int i = 0; i < 3; i++)
			s.rows[i].text[0] = "Item " + std::to_string(i + 1);
		break;
	case GAMETEXT: s.text = "~y~Hello ~w~world"; break;
	case CHAT: s.text = "Welcome to the server!"; break;
	case BUBBLE: s.text = "Hello there!"; break;
	}
	gScreens.push_back(s);
	gSelected = (int)gScreens.size() - 1;
	gMenuRow = 0;
	changed();
}

const char *const gKindIcons[NUM_KINDS] = { ICON_FA_WINDOW_MAXIMIZE, ICON_FA_LIST, ICON_FA_FONT, ICON_FA_USERS, ICON_FA_USER };

void
duplicateSelected(void)
{
	Screen copy = gScreens[gSelected];
	copy.name = freeName(copy.name, copy.kind, -1);
	if(copy.kind == DIALOG)
		for(const Screen &other : gScreens)
			if(other.kind == DIALOG)
				copy.id = std::min(32767, std::max(copy.id, other.id + 1));
	gScreens.insert(gScreens.begin() + gSelected + 1, copy);
	gSelected++;
	changed();
}

void
removeSelected(void)
{
	gScreens.erase(gScreens.begin() + gSelected);
	gSelected = std::min(gSelected, (int)gScreens.size() - 1);
	gMenuRow = 0;
	changed();
}

// Each kind under its name, in the order they were added.
void
drawList(void)
{
	int command = -1;
	for(int k = 0; k < NUM_KINDS; k++){
		bool heading = false;
		for(int i = 0; i < (int)gScreens.size(); i++){
			if(gScreens[i].kind != k)
				continue;
			if(!heading){
				if(ImGui::GetCursorPosY() > ImGui::GetStyle().WindowPadding.y + 1.0f)
					ImGui::Spacing();
				ImGui::TextDisabled("%s  %s", gKindIcons[k], _(gKindNames[k]));
				heading = true;
			}
			ImGui::PushID(i);
			ImGui::Indent(ImGui::GetFontSize() * 0.6f);
			if(ImGui::Selectable(gScreens[i].name.c_str(), gSelected == i)){
				gSelected = i;
				gMenuRow = 0;
			}
			if(ImGui::BeginPopupContextItem("##client_screen_actions")){
				gSelected = i;
				if(ImGui::MenuItemEx(L("Duplicate"), ICON_FA_CLONE)) command = CLIENT_SCREENS_DUPLICATE;
				if(ImGui::MenuItemEx(L("Remove"), ICON_FA_TRASH)) command = CLIENT_SCREENS_REMOVE;
				if(ImGui::MenuItemEx(L("Copy Pawn"), ICON_FA_COPY)) command = CLIENT_SCREENS_COPY_PAWN;
				ImGui::EndPopup();
			}
			ImGui::Unindent(ImGui::GetFontSize() * 0.6f);
			ImGui::PopID();
		}
	}
	if(gScreens.empty())
		ImGui::TextWrapped("%s", _("Nothing yet: add a dialog, a menu or a text."));
	if(command >= 0)
		ClientScreensDo(command);
}

void
drawPreview(const Screen &s, float height)
{
	const int w = gResolutions[gResolution].w, h = gResolutions[gResolution].h;
	ImVec2 room(ImGui::GetContentRegionAvail().x, height);
	if(room.x < 32.0f || room.y < 32.0f)
		return;
	// The part shown, in the player's pixels.
	float fx = 0.0f, fy = 0.0f, fw = (float)w, fh = (float)h;
	if(!gWholeScreen && s.kind == DIALOG && !s.title.empty() && !s.text.empty()){
		DialogLayout l = layoutDialog(s, w);
		fw = l.width + 40.0f; fh = l.height + 40.0f;
		fx = (w - fw) * 0.5f; fy = (h - fh) * 0.5f;
	}else if(!gWholeScreen && s.kind == CHAT){
		fh = 20.0f + chatFontSize(w) * std::max(4, (int)splitLines(s.text).size());
		fw = 90.0f;
		for(const std::string &line : splitLines(s.text))
			fw = std::max(fw, 90.0f + textWidth(line, chatFontSize(w)));
	}else if(!gWholeScreen && s.kind == BUBBLE){
		fw = 420.0f; fh = 280.0f;
		fx = (w - fw) * 0.5f; fy = h * 0.5f - 170.0f;
	}
	bool part = fw != w || fh != h;
	float scale = std::min(room.x / fw, room.y / fh);
	if(part)
		scale = std::min(scale, 1.5f);
	ImVec2 at = ImGui::GetCursorScreenPos();
	ImGui::Dummy(room);
	// A part takes the whole room, with what is around it.
	ImVec2 from = at, end = ImVec2(at.x + room.x, at.y + room.y);
	if(!part){
		from.x = at.x + floorf((room.x - fw * scale) * 0.5f);
		end = ImVec2(from.x + fw * scale, from.y + fh * scale);
	}
	View v = { ImGui::GetWindowDrawList(), ImVec2(floorf((from.x + end.x) * 0.5f - (fx + fw * 0.5f) * scale),
		floorf((from.y + end.y) * 0.5f - (fy + fh * 0.5f) * scale)), scale };
	if(s.kind == CHAT && part)
		v.origin = from;	// it starts in the screen's corner
	v.dl->PushClipRect(from, end, true);
	v.dl->AddRectFilled(from, end, IM_COL32(30, 32, 36, 255));	// outside the screen
	at = v.at(0.0f, 0.0f);
	// A plain sky and ground: what is over it is what matters.
	v.dl->AddRectFilledMultiColor(at, v.at((float)w, h * 0.6f), IM_COL32(92, 130, 176, 255), IM_COL32(92, 130, 176, 255),
		IM_COL32(170, 188, 204, 255), IM_COL32(170, 188, 204, 255));
	v.dl->AddRectFilled(v.at(0.0f, h * 0.6f), v.at((float)w, (float)h), IM_COL32(104, 110, 100, 255));
	float sx = w * scale / 640.0f, sy = h * scale / 448.0f;
	switch(s.kind){
	case DIALOG: drawDialog(v, s, w, h); break;
	case MENU: drawMenu(v, s, sx, sy); break;
	case GAMETEXT: drawGameText(v, s, sx, sy); break;
	case CHAT: drawChat(v, s, w); break;
	case BUBBLE: drawBubble(v, s, w, h); break;
	}
	v.dl->PopClipRect();
}

void
drawProperties(Screen &s)
{
	bool changed = false;
	ImGui::PushItemWidth(-ImGui::GetFontSize() * 8.0f);
	static std::string name;
	static bool naming;
	if(!naming)
		name = s.name;
	textField(L("Name"), name);
	naming = ImGui::IsItemActive();
	if(ImGui::IsItemDeactivatedAfterEdit()){
		s.name = freeName(name, s.kind, gSelected);
		changed = true;
	}
	ImGui::SetItemTooltip("%s", _("Part of the Pawn names. Letters, digits and _."));
	switch(s.kind){
	case DIALOG:{
		if(ImGui::BeginCombo(L("Style"), gDialogStyles[s.style] + strlen("DIALOG_STYLE_"))){
			for(int i = 0; i < NUM_DIALOG_STYLES; i++)
				if(ImGui::Selectable(gDialogStyles[i] + strlen("DIALOG_STYLE_"), s.style == i)){
					s.style = i;
					changed = true;
				}
			ImGui::EndCombo();
		}
		if(ImGui::InputInt(L("Dialog ID"), &s.id)){
			s.id = clampInt(s.id, 0, 32767);
			changed = true;
		}
		changed |= textField(L("Title"), s.title);
		changed |= textArea("##client_screen_text", s.text, 16.0f, ImGuiInputTextFlags_AllowTabInput);
		if(s.style == DS_TABLIST || s.style == DS_TABLIST_HEADERS)
			ImGui::TextDisabled("%s", _("One row a line, a Tab between its cells."));
		else if(s.style == DS_LIST)
			ImGui::TextDisabled("%s", _("One row a line."));
		changed |= textField(L("Button 1"), s.button[0]);
		changed |= textField(L("Button 2"), s.button[1]);
		break;
	}
	case MENU:{
		changed |= textField(L("Title"), s.title);
		int two = s.columns - 1;
		const char *columns[] = { "1", "2" };
		if(ImGui::Combo(L("Columns"), &two, columns, 2)){
			s.columns = two + 1;
			changed = true;
		}
		changed |= ImGui::DragFloat2(L("Position"), &s.x, 1.0f, -640.0f, 640.0f, "%.1f");
		changed |= ImGui::DragFloat(L("Column width"), &s.width[0], 1.0f, 1.0f, 640.0f, "%.1f");
		s.width[1] = s.width[0];	// what the client does
		for(int c = 0; c < s.columns; c++)
			changed |= textField(c == 0 ? L("Header 1") : L("Header 2"), s.header[c]);
		int removeRow = -1;
		if(ImGui::BeginTable("##client_menu_rows", s.columns + 2, ImGuiTableFlags_SizingStretchSame)){
			ImGui::TableSetupColumn("##on", ImGuiTableColumnFlags_WidthFixed);
			for(int c = 0; c < s.columns; c++)
				ImGui::TableSetupColumn(c == 0 ? "##one" : "##two", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn("##actions", ImGuiTableColumnFlags_WidthFixed);
			for(int r = 0; r < (int)s.rows.size(); r++){
				ImGui::PushID(r);
				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				bool on = !s.rows[r].disabled;
				if(ImGui::Checkbox("##row_enabled", &on)){
					s.rows[r].disabled = !on;
					changed = true;
				}
				ImGui::SetItemTooltip("%s", _("Off: the row shows grey and can't be picked (DisableMenuRow)."));
				for(int c = 0; c < s.columns; c++){
					ImGui::TableNextColumn();
					ImGui::SetNextItemWidth(-FLT_MIN);
					changed |= textField(c == 0 ? "##row_text" : "##row_text2", s.rows[r].text[c]);
					if(ImGui::IsItemActive())
						gMenuRow = r;
				}
				ImGui::TableNextColumn();
				if(ImGui::SmallButton(ICON_FA_TRASH "##row_remove"))
					removeRow = r;
				ImGui::SetItemTooltip("%s", _("Remove"));
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		if(removeRow >= 0){
			s.rows.erase(s.rows.begin() + removeRow);
			changed = true;
		}
		ImGui::BeginDisabled((int)s.rows.size() >= MENU_ROWS);
		if(ImGui::Button(TI(ICON_FA_PLUS, "Add row"))){
			s.rows.push_back(MenuRow());
			s.rows.back().text[0] = "Item " + std::to_string(s.rows.size());
			changed = true;
		}
		ImGui::EndDisabled();
		ImGui::SetItemTooltip(_("A menu has %d rows at most."), MENU_ROWS);
		break;
	}
	case GAMETEXT:
		if(ImGui::BeginCombo(L("Style"), format("%d  %s", s.gameStyle, _(gGameTextNames[s.gameStyle])).c_str())){
			for(int i = 0; i < NUM_GAME_TEXTS; i++)
				if(ImGui::Selectable(format(i < NUM_NATIVE_TEXTS ? "%d  %s" : "%d  %s (GameText+)", i, _(gGameTextNames[i])).c_str(), s.gameStyle == i)){
					s.gameStyle = i;
					changed = true;
				}
			ImGui::EndCombo();
		}
		if(s.gameStyle >= NUM_NATIVE_TEXTS)
			ImGui::TextDisabled("%s", _("This style needs the GameText+ include (gametext_plus.inc) in your gamemode."));
		changed |= textArea("##client_screen_text", s.text, 4.0f);
		ImGui::TextDisabled("%s", _("~r~ red, ~g~ green, ~b~ blue, ~y~ yellow, ~p~ purple, ~w~ white, ~h~ lighter, ~n~ new line."));
		break;
	case CHAT:
		changed |= textArea("##client_screen_text", s.text, 6.0f);
		ImGui::TextDisabled("%s", _("One message a line."));
		changed |= colourField(L("Colour"), &s.colour);
		break;
	case BUBBLE:
		changed |= textArea("##client_screen_text", s.text, 4.0f);
		changed |= colourField(L("Colour"), &s.colour);
		if(ImGui::InputFloat(L("Distance"), &s.distance, 1.0f, 10.0f, "%.1f")){
			s.distance = std::max(0.0f, finite(s.distance, 20.0f));
			changed = true;
		}
		break;
	}
	if(s.kind == GAMETEXT || s.kind == BUBBLE)
		if(ImGui::InputInt(L("Time (ms)"), &s.ms, 500, 1000)){
			s.ms = std::max(1, s.ms);
			changed = true;
		}
	if(s.kind == DIALOG || s.kind == CHAT || s.kind == BUBBLE){
		static float tag[3] = { 1.0f, 0.8f, 0.2f };
		ImGui::ColorEdit3("##client_screen_tag", tag, ImGuiColorEditFlags_NoInputs);
		ImGui::SameLine();
		if(ImGui::Button(TI(ICON_FA_PAINTBRUSH, "Add colour tag"))){
			s.text += format("{%02X%02X%02X}", (int)(tag[0] * 255.0f + 0.5f), (int)(tag[1] * 255.0f + 0.5f), (int)(tag[2] * 255.0f + 0.5f));
			changed = true;
		}
		ImGui::SetItemTooltip("%s", _("Puts {RRGGBB} at the end of the text: what comes after it has this colour."));
	}
	ImGui::PopItemWidth();
	if(changed)
		gDirty = gChanged = true;
}

// What the client would cut, skip or crash on, under the preview.
float
problemsHeight(const std::vector<std::string> &list, float width)
{
	float h = 0.0f;
	for(const std::string &p : list)
		h += ImGui::CalcTextSize((std::string(ICON_FA_TRIANGLE_EXCLAMATION " ") + p).c_str(), nil, false, width).y +
			ImGui::GetStyle().ItemSpacing.y;
	return h;
}

void
drawProblems(const std::vector<std::string> &list)
{
	ImGui::PushStyleColor(ImGuiCol_Text, UiSemanticColor(UI_COLOR_WARNING));
	for(const std::string &p : list)
		ImGui::TextWrapped(ICON_FA_TRIANGLE_EXCLAMATION " %s", p.c_str());
	ImGui::PopStyleColor();
}

bool
writeFile(const char *path, const std::string &code)
{
	std::string bytes = EncodePawnFileText(code, GetPawnTextEncoding()), temporary = std::string(path) + ".tmp";
	FILE *f = EnsureParentDirectoriesForPath(path) ? fopen(temporary.c_str(), "wb") : nil;
	if(f == nil)
		return false;
	bool written = fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
	written = fclose(f) == 0 && written;
	if(written && ReplaceFileWith(temporary.c_str(), path))
		return true;
	remove(temporary.c_str());
	return false;
}

void
drawSavePopup(void)
{
	const char *title = L("Save client screens");
	if(gOpenSave){
		gOpenSave = false;
		if(!gSavePath[0]){
			std::string dir = WorkspaceDefaultDir("gamemodes");
			snprintf(gSavePath, sizeof(gSavePath), "%s/client_screens.pwn", dir.empty() ? "." : dir.c_str());
		}
		ImGui::OpenPopup(title);
	}
	ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	if(ImGui::BeginPopupModal(title, nil, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)){
		ImGui::TextDisabled("%s", _("A file your gamemode includes (#include \"client_screens.pwn\")."));
		ImGui::SetNextItemWidth(ImGui::GetFontSize() * 34.0f);
		ImGui::InputText("##client_screens_file", gSavePath, sizeof(gSavePath));
		if(ImGui::Button(_("Save"))){
			if(writeFile(gSavePath, buildFile(true)))
				Toast(TOAST_SAVE, _("Saved %s"), gSavePath);
			else
				ToastFor(TOAST_SAVE, 5.0f, _("Could not save %s"), gSavePath);
			ImGui::CloseCurrentPopup();
		}
		ImGui::SameLine();
		if(ImGui::Button(_("Cancel")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
}

bool
hasSelected(void)
{
	return gSelected >= 0 && gSelected < (int)gScreens.size();
}

// The preview in the middle, as large as the page allows.
void
drawCentre(void)
{
	float em = ImGui::GetFontSize();
	if(!hasSelected()){
		const char *text = _("Dialogs, menus, game text and chat messages, as the player's client shows them. Add one to start.");
		ImVec2 room = ImGui::GetContentRegionAvail();
		float wrap = std::min(room.x - em * 2.0f, em * 26.0f);
		if(wrap < em * 4.0f)
			return;
		ImVec2 size = ImGui::CalcTextSize(text, nil, false, wrap);
		ImGui::SetCursorPos(ImVec2((room.x - size.x) * 0.5f, (room.y - size.y) * 0.45f));
		ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrap);
		ImGui::TextDisabled("%s", text);
		ImGui::PopTextWrapPos();
		return;
	}
	const Screen &s = gScreens[gSelected];
	ImGui::SetNextItemWidth(em * 9.0f);
	if(ImGui::BeginCombo(L("Player's screen"), format("%d x %d", gResolutions[gResolution].w, gResolutions[gResolution].h).c_str())){
		for(int i = 0; i < NUM_RESOLUTIONS; i++)
			if(ImGui::Selectable(format("%d x %d", gResolutions[i].w, gResolutions[i].h).c_str(), gResolution == i))
				gResolution = i;
		ImGui::EndCombo();
	}
	ImGui::SameLine(0.0f, em);
	ImGui::Checkbox(L("Whole screen"), &gWholeScreen);
	ImGui::SetItemTooltip("%s", _("Off: closer, only the part with the text."));
	std::vector<std::string> list = problems(s);
	float warnings = std::min(problemsHeight(list, ImGui::GetContentRegionAvail().x), ImGui::GetContentRegionAvail().y * 0.4f);
	ImVec2 room = ImGui::GetContentRegionAvail();
	float height = room.y - warnings - (list.empty() ? 0.0f : ImGui::GetStyle().ItemSpacing.y);
	if(gWholeScreen)	// no taller than the screen's shape, so the warnings follow it
		height = std::min(height, room.x * gResolutions[gResolution].h / gResolutions[gResolution].w);
	drawPreview(s, floorf(height));
	drawProblems(list);
}

}	// namespace

int ClientScreenKinds(void) { return NUM_KINDS; }
const char *ClientScreenKindName(int kind) { return gKindNames[kind]; }

bool
ClientScreensCan(int command)
{
	switch(command){
	case CLIENT_SCREENS_UNDO: return gChanged || !gUndo.empty();
	case CLIENT_SCREENS_REDO: return !gChanged && !gRedo.empty();
	case CLIENT_SCREENS_SAVE_PAWN: return !gScreens.empty();
	case CLIENT_SCREENS_DUPLICATE:
	case CLIENT_SCREENS_REMOVE:
	case CLIENT_SCREENS_COPY_PAWN: return hasSelected();
	}
	return command >= CLIENT_SCREENS_ADD && command < CLIENT_SCREENS_ADD + NUM_KINDS;
}

void
ClientScreensDo(int command)
{
	if(!gLoaded)
		load();
	if(!ClientScreensCan(command))
		return;
	switch(command){
	case CLIENT_SCREENS_UNDO: step(gUndo, gRedo); return;
	case CLIENT_SCREENS_REDO: step(gRedo, gUndo); return;
	case CLIENT_SCREENS_SAVE_PAWN: gOpenSave = true; return;
	case CLIENT_SCREENS_COPY_PAWN:
		ImGui::SetClipboardText(buildFile(false).c_str());
		Toast(TOAST_SAVE, _("Code of %s copied"), gScreens[gSelected].name.c_str());
		return;
	}
	commitStep();
	if(command == CLIENT_SCREENS_DUPLICATE) duplicateSelected();
	else if(command == CLIENT_SCREENS_REMOVE) removeSelected();
	else addScreen(command - CLIENT_SCREENS_ADD);
	commitStep();
}

void
ClientScreensFlush(void)
{
	commitStep();
	if(gDirty)
		save();
}

void
DrawClientScreens(void)
{
	if(!gLoaded)
		load();
	float em = ImGui::GetFontSize();
	ImGuiViewport *vp = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(vp->WorkPos);
	ImGui::SetNextWindowSize(vp->WorkSize);
	ImGui::SetNextWindowViewport(vp->ID);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
	bool shown = ImGui::Begin("###client_screens", nil, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoBringToFrontOnFocus);
	ImGui::PopStyleVar(2);
	if(shown){
		float all = ImGui::GetContentRegionAvail().x, gap = ImGui::GetStyle().ItemSpacing.x;
		float left = floorf(std::min(em * 14.0f, all * 0.2f)), right = floorf(std::min(em * 27.0f, all * 0.38f));
		if(ImGui::BeginChild("##client_screens_list", ImVec2(left, 0), ImGuiChildFlags_Borders))
			drawList();
		ImGui::EndChild();
		ImGui::SameLine();
		if(ImGui::BeginChild("##client_screens_preview", ImVec2(all - left - right - gap * 2.0f, 0)))
			drawCentre();
		ImGui::EndChild();
		ImGui::SameLine();
		if(ImGui::BeginChild("##client_screens_properties", ImVec2(0, 0), ImGuiChildFlags_Borders) && hasSelected())
			drawProperties(gScreens[gSelected]);
		ImGui::EndChild();
		drawSavePopup();
	}
	ImGui::End();
	// A step, and the file, once the typing or dragging ends; the file also
	// every two seconds of it.
	if(!ImGui::IsAnyItemActive())
		commitStep();
	if(gDirty && (!ImGui::IsAnyItemActive() || ImGui::GetTime() - gLastSave > 2.0))
		save();
}
