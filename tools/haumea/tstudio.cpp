// SPDX-License-Identifier: GPL-2.0-or-later
#include "haumea.h"
#include "workspace.h"
#include "tstudio_textures.h"
#include "encoding.h"
#include "trains.h"
#include "rec.h"
#include "npcpreview.h"
#include "sqlite3/sqlite3.h"

#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdarg.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <sys/stat.h>
#include <errno.h>
#include <time.h>
#include <ctype.h>

// ---- Texture Studio's texture list ----

// The server's own copy, where Texture Studio installs it, wins over the
// bundled one: a .db saved with another Texture Studio version numbers its
// textures by that version's list.
static const char *tstudioListPaths[] = {
	"filterscripts/tstudio/alltextures.pwn",
	"qawno/include/tstudio/alltextures.pwn",
	"pawno/include/tstudio/alltextures.pwn",
};

static long long
fileTime(const std::string &path)
{
	struct stat st;
	if(stat(path.c_str(), &st) != 0)
		return -1;
#ifdef _WIN32
	bool file = (st.st_mode & _S_IFMT) == _S_IFREG;
#else
	bool file = S_ISREG(st.st_mode);
#endif
	return file ? (long long)st.st_mtime : -1;
}

const TStudioTexture*
TStudioTextureList(int *count, std::string *source)
{
	static std::string loadedFrom;
	static long long loadedTime = -1;
	static std::vector<std::string> strings;	// what the workspace list points into
	static std::vector<TStudioTexture> workspaceList;
	std::string found;
	for(const char *rel : tstudioListPaths){
		std::string path = WorkspacePath(rel);
		if(!path.empty() && fileTime(path) >= 0){
			found = path;
			break;
		}
	}
	long long mtime = found.empty() ? -1 : fileTime(found);
	if(found != loadedFrom || mtime != loadedTime){
		loadedFrom = found;
		loadedTime = mtime;
		workspaceList.clear();
		strings.clear();
		FILE *f = found.empty() ? nil : fopen(found.c_str(), "rb");
		if(f){
			// Rows of ObjectTextures[][TEXTUREDEF]: { model, "txd", "texture" },
			std::vector<std::pair<int, std::pair<std::string, std::string>>> rows;
			char line[512];
			bool inTable = false;
			while(fgets(line, sizeof(line), f)){
				if(!inTable){
					inTable = strstr(line, "ObjectTextures[][TEXTUREDEF]") != nil;
					continue;
				}
				const char *p = line;
				while(*p == ' ' || *p == '\t') p++;
				if(p[0] == '}' && p[1] == ';')
					break;
				int model;
				char txd[128], tex[128];
				if(sscanf(p, "{ %d , \"%127[^\"]\" , \"%127[^\"]\" }", &model, txd, tex) == 3 ||
				   sscanf(p, "{%d,\"%127[^\"]\",\"%127[^\"]\"}", &model, txd, tex) == 3)
					rows.push_back({ model, { txd, tex } });
			}
			fclose(f);
			// Too short to be the list (an unrelated file): use the bundled one.
			if(rows.size() > 1000){
				strings.reserve(rows.size() * 2);
				for(auto &r : rows){
					strings.push_back(r.second.first);
					strings.push_back(r.second.second);
				}
				for(size_t i = 0; i < rows.size(); i++)
					workspaceList.push_back({ rows[i].first, strings[2*i].c_str(), strings[2*i+1].c_str() });
			}
		}
	}
	if(!workspaceList.empty()){
		if(source) *source = loadedFrom;
		*count = (int)workspaceList.size();
		return workspaceList.data();
	}
	if(source) *source = "bundled";
	*count = (int)(sizeof(tstudioTextures)/sizeof(tstudioTextures[0]));
	return tstudioTextures;
}

// Texture Studio maps (scriptfiles/tstudio/SavedMaps/*.db) are SQLite files.
// They are read here without SQLite itself: only reading is needed, and the
// tables are small. Each map is turned into the Pawn calls Texture Studio's
// own export writes and handed to the Pawn importer.

namespace {

// ---- Read-only SQLite ----

struct SqlValue
{
	enum { NUL, INT, REAL, TEXT } type;
	int64 i;
	double f;
	std::string s;	// text and blobs, as bytes

	double number(double fallback = 0.0) const {
		return type == INT ? (double)i : type == REAL ? f : fallback;
	}
	int64 integer(int64 fallback = 0) const {
		return type == INT ? i : type == REAL ? (int64)f : fallback;
	}
};

struct SqlTable
{
	std::vector<std::string> columns;
	std::vector<std::vector<SqlValue>> rows;

	int column(const char *name) const {
		for(size_t c = 0; c < columns.size(); c++)
			if(rw::strcmp_ci(columns[c].c_str(), name) == 0)
				return (int)c;
		return -1;
	}
	// A row's value, or a null one for columns added after the row was written.
	const SqlValue &get(const std::vector<SqlValue> &row, const char *name) const {
		static const SqlValue none = { SqlValue::NUL, 0, 0.0, std::string() };
		int c = column(name);
		return c >= 0 && c < (int)row.size() ? row[c] : none;
	}
};

class SqliteFile
{
public:
	bool open(const char *path, std::string &error);
	bool table(const char *name, SqlTable &out);

private:
	std::vector<uint8> data;
	uint32 pageSize = 0, usable = 0;
	size_t pagesWalked = 0;	// of the table being read; no page is in it twice
	std::map<std::string, std::pair<uint32, std::string>> tables;	// name -> rootpage, sql

	const uint8 *page(uint32 number) const {
		if(number == 0 || (uint64)number * pageSize > data.size())
			return nil;
		return &data[(size_t)(number - 1) * pageSize];
	}
	static uint64 varint(const uint8 *p, const uint8 *end, int *length);
	bool payload(const uint8 *cell, const uint8 *end, std::string &out);
	void walk(uint32 pageNumber, int depth, std::vector<std::string> &records);
	static void decode(const std::string &record, std::vector<SqlValue> &out);
};

static uint32
be16(const uint8 *p)
{
	return (uint32)p[0] << 8 | p[1];
}

static uint32
be32(const uint8 *p)
{
	return (uint32)p[0] << 24 | (uint32)p[1] << 16 | (uint32)p[2] << 8 | p[3];
}

uint64
SqliteFile::varint(const uint8 *p, const uint8 *end, int *length)
{
	uint64 v = 0;
	for(int i = 0; i < 9 && p + i < end; i++){
		if(i == 8){
			v = (v << 8) | p[i];
			*length = 9;
			return v;
		}
		v = (v << 7) | (p[i] & 0x7F);
		if((p[i] & 0x80) == 0){
			*length = i + 1;
			return v;
		}
	}
	*length = 1;
	return v;
}

bool
SqliteFile::open(const char *path, std::string &error)
{
	FILE *f = fopen(path, "rb");
	if(f == nil){
		error = "could not open the file";
		return false;
	}
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	data.resize(size > 0 ? (size_t)size : 0);
	bool ok = size > 100 && fread(data.data(), 1, data.size(), f) == data.size();
	fclose(f);
	if(!ok || memcmp(data.data(), "SQLite format 3", 16) != 0){
		error = "not an SQLite database";
		return false;
	}
	pageSize = be16(&data[16]);
	if(pageSize == 1)
		pageSize = 65536;
	usable = pageSize - data[20];
	if(pageSize < 512 || usable < 480){
		error = "unsupported page size";
		return false;
	}
	// sqlite_master: type, name, tbl_name, rootpage, sql
	std::vector<std::string> records;
	pagesWalked = 0;
	walk(1, 0, records);
	for(size_t r = 0; r < records.size(); r++){
		std::vector<SqlValue> row;
		decode(records[r], row);
		if(row.size() >= 5 && row[0].s == "table")
			tables[row[1].s] = std::make_pair((uint32)row[3].integer(), row[4].s);
	}
	if(tables.empty()){
		error = "no tables found";
		return false;
	}
	return true;
}

// A table-leaf cell's record, following overflow pages.
bool
SqliteFile::payload(const uint8 *cell, const uint8 *end, std::string &out)
{
	int n;
	uint64 size = varint(cell, end, &n);
	cell += n;
	varint(cell, end, &n);	// rowid
	cell += n;
	if(size > data.size())
		return false;
	uint32 maxLocal = usable - 35;
	uint32 local = (uint32)size;
	if(size > maxLocal){
		uint32 minLocal = (usable - 12) * 32 / 255 - 23;
		uint32 k = minLocal + (uint32)((size - minLocal) % (usable - 4));
		local = k <= maxLocal ? k : minLocal;
	}
	if(cell + local > end)
		return false;
	out.assign((const char*)cell, local);
	if(local == size)
		return true;
	if(cell + local + 4 > end)
		return false;
	uint32 next = be32(cell + local);
	while(next != 0 && out.size() < size){
		const uint8 *overflow = page(next);
		if(overflow == nil)
			return false;
		uint32 chunk = std::min<uint64>(usable - 4, size - out.size());
		out.append((const char*)overflow + 4, chunk);
		next = be32(overflow);
	}
	return out.size() == size;
}

void
SqliteFile::walk(uint32 pageNumber, int depth, std::vector<std::string> &records)
{
	const uint8 *base = page(pageNumber);
	if(base == nil || depth > 32)
		return;
	const uint8 *end = base + pageSize;
	const uint8 *header = pageNumber == 1 ? base + 100 : base;
	uint8 kind = header[0];
	uint32 cells = be16(header + 3);
	// A damaged file: more cells than the page holds, or pages in a ring.
	if((size_t)(header - base) + 12 + cells * 2 > pageSize || ++pagesWalked > data.size() / pageSize)
		return;
	if(kind == 0x0D){	// table leaf
		for(uint32 c = 0; c < cells; c++){
			const uint8 *cell = base + be16(header + 8 + c * 2);
			std::string record;
			if(cell < end && payload(cell, end, record))
				records.push_back(record);
		}
	}else if(kind == 0x05){	// table interior
		for(uint32 c = 0; c < cells; c++)
			walk(be32(base + be16(header + 12 + c * 2)), depth + 1, records);
		walk(be32(header + 8), depth + 1, records);
	}
}

void
SqliteFile::decode(const std::string &record, std::vector<SqlValue> &out)
{
	const uint8 *p = (const uint8*)record.data();
	const uint8 *end = p + record.size();
	int n;
	uint64 headerSize = varint(p, end, &n);
	const uint8 *type = p + n;
	const uint8 *body = p + headerSize;
	while(type < p + headerSize && body <= end){
		uint64 serial = varint(type, end, &n);
		type += n;
		SqlValue v = { SqlValue::NUL, 0, 0.0, std::string() };
		static const int intSizes[] = { 0, 1, 2, 3, 4, 6, 8 };
		if(serial >= 1 && serial <= 6){
			int size = intSizes[serial];
			if(body + size > end)
				break;
			uint64 value = (body[0] & 0x80) ? ~(uint64)0 : 0;	// sign extend
			for(int b = 0; b < size; b++)
				value = (value << 8) | body[b];
			v.type = SqlValue::INT;
			v.i = (int64)value;
			body += size;
		}else if(serial == 7){
			if(body + 8 > end)
				break;
			uint64 bits = 0;
			for(int b = 0; b < 8; b++)
				bits = (bits << 8) | body[b];
			memcpy(&v.f, &bits, 8);
			v.type = SqlValue::REAL;
			body += 8;
		}else if(serial == 8 || serial == 9){
			v.type = SqlValue::INT;
			v.i = serial == 9;
		}else if(serial >= 12){
			uint64 size = (serial - 12) / 2;
			if(body + size > end)
				break;
			v.type = SqlValue::TEXT;
			v.s.assign((const char*)body, (size_t)size);
			body += size;
		}
		out.push_back(v);
	}
}

// Column names from a CREATE TABLE statement, in order.
static void
columnsFromSql(const std::string &sql, std::vector<std::string> &columns)
{
	size_t open = sql.find('('), close = sql.rfind(')');
	if(open == std::string::npos || close == std::string::npos || close <= open)
		return;
	std::string body = sql.substr(open + 1, close - open - 1);
	int depth = 0;
	bool quote = false;
	size_t start = 0;
	for(size_t i = 0; i <= body.size(); i++){
		char c = i < body.size() ? body[i] : ',';
		if(c == '\'') quote = !quote;
		if(quote) continue;
		if(c == '(') depth++;
		else if(c == ')') depth--;
		else if(c == ',' && depth == 0){
			std::string def = body.substr(start, i - start);
			size_t a = def.find_first_not_of(" \t\r\n");
			if(a != std::string::npos){
				char q = def[a];
				size_t b;
				if(q == '`' || q == '"' || q == '['){
					char close = q == '[' ? ']' : q;
					b = def.find(close, a + 1);
					columns.push_back(def.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1));
				}else{
					b = def.find_first_of(" \t\r\n", a);
					columns.push_back(def.substr(a, b == std::string::npos ? std::string::npos : b - a));
				}
			}
			start = i + 1;
		}
	}
}

bool
SqliteFile::table(const char *name, SqlTable &out)
{
	std::map<std::string, std::pair<uint32, std::string>>::iterator it = tables.begin();
	for(; it != tables.end(); ++it)
		if(rw::strcmp_ci(it->first.c_str(), name) == 0)
			break;
	if(it == tables.end())
		return false;
	columnsFromSql(it->second.second, out.columns);
	std::vector<std::string> records;
	pagesWalked = 0;
	walk(it->second.first, 0, records);
	for(size_t r = 0; r < records.size(); r++){
		out.rows.push_back(std::vector<SqlValue>());
		decode(records[r], out.rows.back());
	}
	return true;
}

// ---- Texture Studio ----

// SQLitei's DB::TYPE_ARRAY: a 4 byte length (7 bits per byte, including the
// header itself), then one byte per small value (10xxxxxx, 11xxxxxx when
// negative) or 01xxxxxx groups of 6 bits ending with a byte that has 0x80.
static std::vector<int32>
decompressArray(const std::string &bytes, size_t count)
{
	std::vector<int32> out(count, 0);
	const uint8 *p = (const uint8*)bytes.data();
	if(bytes.size() < 4)
		return out;
	size_t total = ((size_t)(p[0] & 0x7F) << 21) | ((size_t)(p[1] & 0x7F) << 14) |
		((size_t)(p[2] & 0x7F) << 7) | (p[3] & 0x7F);
	total = std::min(total, bytes.size());
	size_t o = 0;
	for(size_t i = 4; i < total && o < count; i++){
		if(p[i] & 0x80){
			out[o++] = (p[i] & 0x40) ? -(int32)(p[i] & 0x3F) : (int32)(p[i] & 0x3F);
		}else{
			uint32 v = p[i] & 0x3F;
			while(i + 1 < total){
				v = (v << 6) | (p[++i] & 0x3F);
				if(p[i] & 0x80)
					break;
			}
			out[o++] = (int32)v;
		}
	}
	return out;
}

static const char *tstudioFonts[] = {
	"Arial", "courier", "Webdings", "Wingdings", "GTAWEAPON3", "Calibri",
	"Engravers MT", "Quartz MS", "Segoe Keycaps", "Fixedsys",
};

static void
appendQuoted(std::string &out, const std::string &text)
{
	// Texture Studio exports its text between quotes as stored, so escapes
	// typed into it (\n) keep working; only quotes need escaping.
	out += '"';
	for(size_t i = 0; i < text.size(); i++){
		if(text[i] == '"') out += "\\\"";
		else if(text[i] == '\n') out += "\\n";
		else if(text[i] != '\r') out += text[i];
	}
	size_t slashes = 0;
	while(slashes < text.size() && text[text.size() - 1 - slashes] == '\\')
		slashes++;
	if(slashes % 2)
		out += '\\';	// alone at the end it would escape the closing quote
	out += '"';
}

static void
appendf(std::string &out, const char *fmt, ...)
{
	char buffer[2048];
	va_list args;
	va_start(args, fmt);
	vsnprintf(buffer, sizeof(buffer), fmt, args);
	va_end(args);
	out += buffer;
}

}	// namespace

bool
BuildTextureStudioPawn(const char *path, std::string &source, std::string &error)
{
	SqliteFile db;
	if(!db.open(path, error))
		return false;
	SqlTable objects, removed, vehicles, settings;
	if(!db.table("Objects", objects)){
		error = "no Objects table; is this a Texture Studio map?";
		return false;
	}
	db.table("RemovedBuildings", removed);
	db.table("Vehicles", vehicles);
	db.table("Settings", settings);

	int world = -1, interior = -1;
	if(!settings.rows.empty()){
		world = (int)settings.get(settings.rows[0], "VirtualWorld").integer(-1);
		interior = (int)settings.get(settings.rows[0], "Interior").integer(-1);
	}

	source = "// Converted by Haumea from the Texture Studio map ";
	source += path;
	source += "\n#include <a_samp>\n#include <streamer>\n\n";

	for(size_t r = 0; r < removed.rows.size(); r++){
		const std::vector<SqlValue> &row = removed.rows[r];
		appendf(source, "RemoveBuildingForPlayer(playerid, %d, %.6f, %.6f, %.6f, %.6f);\n",
			(int)removed.get(row, "ModelID").integer(),
			removed.get(row, "xPos").number(), removed.get(row, "yPos").number(),
			removed.get(row, "zPos").number(), removed.get(row, "Range").number(0.25));
	}

	// Objects in their Texture Studio order.
	std::vector<size_t> order(objects.rows.size());
	for(size_t r = 0; r < order.size(); r++)
		order[r] = r;
	std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b){
		return objects.get(objects.rows[a], "IndexID").integer((int64)a) <
			objects.get(objects.rows[b], "IndexID").integer((int64)b);
	});
	int numTextures;
	const TStudioTexture *tstudioTextures = TStudioTextureList(&numTextures);
	for(size_t k = 0; k < order.size(); k++){
		const std::vector<SqlValue> &row = objects.rows[order[k]];
		float drawDistance = (float)objects.get(row, "DrawDistance").number(300.0);
		source += "tmpobjid = CreateDynamicObject(";
		appendf(source, "%d, %.6f, %.6f, %.6f, %.6f, %.6f, %.6f, %d, %d, -1, STREAMER_OBJECT_SD, ",
			(int)objects.get(row, "ModelID").integer(),
			objects.get(row, "xPos").number(), objects.get(row, "yPos").number(),
			objects.get(row, "zPos").number(), objects.get(row, "rxRot").number(),
			objects.get(row, "ryRot").number(), objects.get(row, "rzRot").number(),
			world, interior);
		if(drawDistance > 0.0f && fabsf(drawDistance - 300.0f) > 0.01f)
			appendf(source, "%.2f);", drawDistance);
		else
			source += "STREAMER_OBJECT_DD);";
		int group = (int)objects.get(row, "GroupID").integer();
		std::string note = objects.get(row, "Note").s;
		if(group > 0 || !note.empty()){
			source += " //";
			if(group > 0)
				appendf(source, " @group(\"Group %d\")", group);
			if(!note.empty()){
				source += " @note(";
				appendQuoted(source, note);
				source += ")";
			}
		}
		source += "\n";

		std::vector<int32> textures = decompressArray(objects.get(row, "TextureIndex").s, MAX_PAWN_MATERIALS);
		std::vector<int32> colors = decompressArray(objects.get(row, "ColorIndex").s, MAX_PAWN_MATERIALS);
		for(int slot = 0; slot < MAX_PAWN_MATERIALS; slot++){
			int t = textures[slot];
			if(t > 0 && t < numTextures)
				appendf(source, "SetDynamicObjectMaterial(tmpobjid, %d, %d, \"%s\", \"%s\", 0x%08X);\n",
					slot, tstudioTextures[t].model, tstudioTextures[t].txd,
					tstudioTextures[t].texture, (uint32)colors[slot]);
			else if(colors[slot] != 0)
				appendf(source, "SetDynamicObjectMaterial(tmpobjid, %d, -1, \"none\", \"none\", 0x%08X);\n",
					slot, (uint32)colors[slot]);
		}
		if(objects.get(row, "usetext").integer() != 0){
			int face = (int)objects.get(row, "FontFace").integer();
			int size = (int)objects.get(row, "FontSize").integer();
			source += "SetDynamicObjectMaterialText(tmpobjid, 0, ";
			appendQuoted(source, objects.get(row, "ObjectText").s);
			appendf(source, ", %d, \"%s\", %d, %d, 0x%08X, 0x%08X, %d);\n",
				// FontSizes[] is OBJECT_MATERIAL_SIZE_32x32 (10) .. 512x512 (140)
				size >= 0 && size < 14 ? (size + 1) * 10 : 90,
				face >= 0 && face < (int)(sizeof(tstudioFonts)/sizeof(tstudioFonts[0])) ?
					tstudioFonts[face] : "Arial",
				(int)objects.get(row, "TextFontSize").integer(24),
				(int)objects.get(row, "FontBold").integer(),
				(uint32)objects.get(row, "FontColor").integer(),
				(uint32)objects.get(row, "BackColor").integer(),
				(int)objects.get(row, "Alignment").integer());
		}
	}

	for(size_t r = 0; r < vehicles.rows.size(); r++){
		const std::vector<SqlValue> &row = vehicles.rows[r];
		int model = (int)vehicles.get(row, "CarModel").integer();
		if(model < 400 || model > 611)
			continue;	// Texture Studio leaves empty vehicle slots as model 0
		appendf(source, "AddStaticVehicleEx(%d, %.6f, %.6f, %.6f, %.6f, %d, %d, 100);\n",
			model,
			vehicles.get(row, "CarSpawnX").number(), vehicles.get(row, "CarSpawnY").number(),
			vehicles.get(row, "CarSpawnZ").number(), vehicles.get(row, "CarSpawnFA").number(),
			(int)vehicles.get(row, "CarColor1").integer(-1),
			(int)vehicles.get(row, "CarColor2").integer(-1));
	}
	return true;
}

int
ImportTextureStudioMap(const char *path, int *numSkipped)
{
	std::string source, error;
	if(!BuildTextureStudioPawn(path, source, error)){
		log("ImportTextureStudioMap: %s: %s\n", path, error.c_str());
		if(numSkipped)
			*numSkipped = 0;
		return -1;
	}
	return ImportPawnSource(source, path, numSkipped);
}

// ---- Writing Texture Studio maps ----
//
// Texture Studio (filterscripts/tstudio) loads a map with SELECT * and reads
// each column by its position, so the tables are made with its own CREATE
// TABLE statements, column for column (tsmain.pwn, vehicles.pwn; version 1.9d).

namespace {

const int TSTUDIO_VERSION = 0x00010904;	// TS_VERSION, 1.9d: from 1.9 on, a map skips its upgrades
const int TSTUDIO_MAX_OBJECTS = 10000;	// MAX_TEXTURE_OBJECTS; IndexID is the slot
const int TSTUDIO_MAX_CARS = 1000;	// MAX_EDIT_CARS
const int TSTUDIO_MAX_REMOVALS = 1000;	// MAX_REMOVE_BUILDING
const int TSTUDIO_MAX_GROUP = 200;	// MAX_GROUPS - 1
const int TSTUDIO_MAX_MATERIALS = 16;	// MAX_MATERIALS
const int TSTUDIO_CAR_COMPONENTS = 14;	// MAX_CAR_COMPONENTS: GetVehicleComponentInSlot's slots
const int TSTUDIO_CAR_OBJECTS = 30;	// MAX_CAR_OBJECTS
const size_t TSTUDIO_TEXT_LEN = 128;	// MAX_TEXT_LENGTH - 1
const size_t TSTUDIO_NOTE_LEN = 63;	// what sqlite_LoadMapObjects reads of a note

const char *tstudioSchema =
	"CREATE TABLE IF NOT EXISTS `Objects` (IndexID INTEGER, ModelID INTEGER, xPos REAL, yPos REAL, "
	"zPos REAL, rxRot REAL, ryRot REAL, rzRot REAL, TextureIndex TEXT, ColorIndex TEXT, "
	"usetext INTEGER, FontFace INTEGER, FontSize INTEGER, FontBold INTEGER, FontColor INTEGER, "
	"BackColor INTEGER, Alignment INTEGER, TextFontSize INTEGER, ObjectText TEXT, GroupID INTEGER, "
	"Note TEXT, DrawDistance REAL DEFAULT 300.0);"
	"CREATE TABLE IF NOT EXISTS `RemovedBuildings` (ModelID INTEGER, xPos REAL, yPos REAL, "
	"zPos REAL, Range REAL);"
	"CREATE TABLE IF NOT EXISTS `Vehicles` (IndexID INTEGER, CarModel INTEGER, CarColor1 INTEGER, "
	"CarColor2 INTEGER, CarPaintJob INTEGER, CarSpawnX REAL, CarSpawnY REAL, CarSpawnZ REAL, "
	"CarSpawnFA REAL, CarComponents TEXT, CarObjectRef TEXT, COX TEXT, COY TEXT, COZ TEXT, "
	"CORX TEXT, CORY TEXT, CORZ TEXT, CarSiren INTEGER);"
	"CREATE TABLE IF NOT EXISTS `Settings` (Version INTEGER DEFAULT 0, LastTime INTEGER DEFAULT 0, "
	"Author TEXT DEFAULT 'Creator', SpawnX REAL DEFAULT 0.0, SpawnY REAL DEFAULT 0.0, "
	"SpawnZ REAL DEFAULT 0.0, Interior INTEGER DEFAULT -1, VirtualWorld INTEGER DEFAULT -1);";

// SQLitei's DB::CompressArray, byte for byte (the inverse of decompressArray):
// a 4 byte length with bit 7 set in each byte, then each value in one byte
// (10xxxxxx, 11xxxxxx negative) or in 6 bit groups from the top, 01xxxxxx,
// the last one 11xxxxxx. Zero bytes pad it to whole cells. No byte before the
// padding is 0: Texture Studio reads it back as a string.
std::string
compressArray(const int32 *values, int count)
{
	std::string out(4, '\0');
	for(int i = 0; i < count; i++){
		int32 v = values[i];
		if(v >= -63 && v <= 63){
			out += (char)(v < 0 ? 0xC0 | -v : 0x80 | v);
			continue;
		}
		uint32 u = (uint32)v;
		int bits = 0;	// DB::FindMSB + 1
		while(bits < 32 && (u >> bits) != 0)
			bits++;
		int shift = bits % 6;
		if(shift)
			out += (char)(0x40 | ((u >> (bits - shift)) & ((1u << shift) - 1)));
		shift = bits - shift;
		while((shift -= 6) >= 0)
			out += (char)(0x40 | ((u >> shift) & 0x3F));
		out.back() = (char)((uint8)out.back() | 0xC0);
	}
	size_t n = out.size();
	out[0] = (char)(0x80 | ((n >> 21) & 0x7F));
	out[1] = (char)(0x80 | ((n >> 14) & 0x7F));
	out[2] = (char)(0x80 | ((n >> 7) & 0x7F));
	out[3] = (char)(0x80 | (n & 0x7F));
	while(out.size() % 4)
		out += '\0';
	return out;
}

int32
tstudioColor(const rw::RGBA &c)
{
	return (int32)((uint32)c.alpha << 24 | (uint32)c.red << 16 | (uint32)c.green << 8 | c.blue);
}

std::string
lowercase(const char *s)
{
	std::string out = s ? s : "";
	for(char &c : out)
		c = (char)tolower((unsigned char)c);
	return out;
}

// Text as Texture Studio keeps it: Windows-1252, a line break as the two
// characters \n (its FixText turns them back), at most `limit` bytes.
std::string
tstudioText(const char *utf8, size_t limit, bool *cut)
{
	std::string text = Utf8ToCp1252(utf8 ? utf8 : "");
	std::string out;
	for(char c : text){
		if(c == '\r')
			continue;
		if(c == '\n')
			out += "\\n";
		else
			out += c;
	}
	if(out.size() > limit){
		out.resize(limit);
		// Not half an escape at the end.
		if(!out.empty() && out.back() == '\\')
			out.pop_back();
		*cut = true;
	}
	return out;
}

// Group names as Texture Studio's numbers: "Group 5" (how imports name
// them) stays 5, other names take the free numbers from 1 in order.
class GroupNumbers
{
public:
	void reserve(const char *name) {
		int n = fixed(name);
		if(n > 0)
			used[n] = true;
	}
	int number(const char *name, bool *overflow) {
		if(name == nil || name[0] == '\0')
			return 0;
		int n = fixed(name);
		if(n > 0)
			return n;
		std::map<std::string, int>::iterator it = given.find(name);
		if(it != given.end())
			return it->second;
		while(next <= TSTUDIO_MAX_GROUP && used[next])
			next++;
		if(next > TSTUDIO_MAX_GROUP){
			*overflow = true;
			return 0;
		}
		used[next] = true;
		given[name] = next;
		return next++;
	}
private:
	bool used[TSTUDIO_MAX_GROUP + 1] = {};
	std::map<std::string, int> given;
	int next = 1;
	static int fixed(const char *name) {
		int n;
		char end;
		if(name && sscanf(name, "Group %d%c", &n, &end) == 1 && n >= 1 && n <= TSTUDIO_MAX_GROUP)
			return n;
		return 0;
	}
};

class Statement
{
public:
	Statement(sqlite3 *db, const char *sql) { sqlite3_prepare_v2(db, sql, -1, &stmt, nil); }
	~Statement() { sqlite3_finalize(stmt); }
	bool ok() const { return stmt != nil; }
	void integer(int i, int64 v) { sqlite3_bind_int64(stmt, i, v); }
	void real(int i, double v) { sqlite3_bind_double(stmt, i, v); }
	void text(int i, const std::string &v) { sqlite3_bind_text(stmt, i, v.c_str(), (int)v.size(), SQLITE_TRANSIENT); }
	void blob(int i, const std::string &v) { sqlite3_bind_blob(stmt, i, v.data(), (int)v.size(), SQLITE_TRANSIENT); }
	bool run() {
		bool done = sqlite3_step(stmt) == SQLITE_DONE;
		sqlite3_reset(stmt);
		sqlite3_clear_bindings(stmt);
		return done;
	}
private:
	sqlite3_stmt *stmt = nil;
};

struct TStudioRemoval { int model; float x, y, z, range; };

}	// namespace

int
ExportTextureStudioMap(const char *path, std::string &error, TStudioExportReport *reportOut)
{
	TStudioExportReport report = TStudioExportReport();
	if(reportOut)
		*reportOut = report;
	error.clear();
	if(path == nil || path[0] == '\0'){
		error = "no file name";
		return -1;
	}
	if(!isSA()){
		error = "Texture Studio maps are only for GTA San Andreas";
		return -1;
	}
	if(!EnsureParentDirectoriesForPath(path)){
		error = std::string("could not create the folder: ") + strerror(errno);
		return -1;
	}
	// The recording player moves elements without marking them; put them back first.
	RecPlayerStopAll();
	NpcPreviewStopAll();

	// Texture Studio's texture numbers: the first entry for a texture wins.
	int numTextures;
	const TStudioTexture *textures = TStudioTextureList(&numTextures, &report.textureList);
	std::map<std::string, int> textureIndex;
	for(int t = 1; t < numTextures; t++){
		char key[32];
		snprintf(key, sizeof(key), "%d|", textures[t].model);
		textureIndex.insert(std::make_pair(key + lowercase(textures[t].txd) + "|" + lowercase(textures[t].texture), t));
	}

	std::vector<ObjectInst*> insts;
	CollectPawnExportInstances(insts);
	std::vector<ObjectInst*> objects, vehicles;
	std::vector<TStudioRemoval> removals;
	for(const PawnAreaRemoval &r : GetPawnAreaRemovals())
		removals.push_back({ -1, r.x, r.y, r.z, r.radius });
	GroupNumbers groups;
	for(ObjectInst *inst : insts){
		if(inst->m_isVehicle){
			vehicles.push_back(inst);
			continue;
		}
		if(IsPlayerAttachedObject(inst) || GetSampElementKind(inst) != SAMP_ELEMENT_OBJECT){
			report.otherElements++;
			continue;
		}
		// A changed or deleted GTA building: removed, and placed again unless deleted.
		if(IsPawnWorldObject(inst)){
			if(!(inst->m_isDeleted && InsidePawnAreaRemoval(inst)))
				removals.push_back({ inst->m_objectId, inst->m_origTranslation.x,
					inst->m_origTranslation.y, inst->m_origTranslation.z, 0.25f });
			if(inst->m_isDeleted)
				continue;
		}
		objects.push_back(inst);
		groups.reserve(GetObjectPawnProperties(inst)->group);
	}
	if((int)objects.size() > TSTUDIO_MAX_OBJECTS){
		report.overLimit += (int)objects.size() - TSTUDIO_MAX_OBJECTS;
		objects.resize(TSTUDIO_MAX_OBJECTS);
	}
	if((int)vehicles.size() > TSTUDIO_MAX_CARS){
		report.overLimit += (int)vehicles.size() - TSTUDIO_MAX_CARS;
		vehicles.resize(TSTUDIO_MAX_CARS);
	}
	if((int)removals.size() > TSTUDIO_MAX_REMOVALS){
		report.overLimit += (int)removals.size() - TSTUDIO_MAX_REMOVALS;
		removals.resize(TSTUDIO_MAX_REMOVALS);
	}

	// Texture Studio has one world and interior for the whole map.
	int world = -1, interior = -1;
	if(!objects.empty()){
		world = GetObjectPawnProperties(objects[0])->virtualWorld;
		interior = GetPawnStreamerInterior(objects[0]);
		bool mixed = false;
		for(ObjectInst *inst : objects)
			if(GetObjectPawnProperties(inst)->virtualWorld != world ||
			   GetPawnStreamerInterior(inst) != interior)
				mixed = true;
		if(mixed){
			for(ObjectInst *inst : objects)
				if(GetObjectPawnProperties(inst)->virtualWorld != -1 || GetPawnStreamerInterior(inst) != -1)
					report.mixedWorlds++;
			world = interior = -1;
		}
	}

	std::string tmp = std::string(path) + ".tmp";
	remove(tmp.c_str());
	sqlite3 *db = nil;
	if(sqlite3_open_v2(tmp.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nil) != SQLITE_OK){
		error = std::string("could not create the file: ") + (db ? sqlite3_errmsg(db) : "out of memory");
		sqlite3_close(db);
		remove(tmp.c_str());
		return -1;
	}
	auto fail = [&](const char *what){
		error = std::string(what) + ": " + sqlite3_errmsg(db);
		sqlite3_close(db);
		remove(tmp.c_str());
		return -1;
	};
	if(sqlite3_exec(db, "PRAGMA journal_mode=MEMORY;", nil, nil, nil) != SQLITE_OK ||
	   sqlite3_exec(db, tstudioSchema, nil, nil, nil) != SQLITE_OK ||
	   sqlite3_exec(db, "BEGIN;", nil, nil, nil) != SQLITE_OK)
		return fail("could not make the tables");

	{
		Statement insert(db, "INSERT INTO `Objects` VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)");
		if(!insert.ok())
			return fail("could not write objects");
		for(size_t k = 0; k < objects.size(); k++){
			ObjectInst *inst = objects[k];
			const ObjectPawnProperties *properties = GetObjectPawnProperties(inst);
			if(properties->attachParent != PAWN_ATTACH_NONE)
				report.attachments++;
			if(properties->moveEnabled)
				report.movingObjects++;
			double rx, ry, rz;
			GetPawnExportRotation(inst, &rx, &ry, &rz);
			int32 texture[TSTUDIO_MAX_MATERIALS] = {}, color[TSTUDIO_MAX_MATERIALS] = {};
			const ObjectMaterialOverride *text = nil;
			for(int slot = 0; slot < MAX_PAWN_MATERIALS && slot < TSTUDIO_MAX_MATERIALS; slot++){
				const ObjectMaterialOverride *m = GetObjectMaterialOverride(inst, slot);
				if(m == nil)
					continue;
				// Only one call per slot survives in game, and text wins.
				if(m->textEnabled){
					if(m->text[0] == '\0')
						continue;
					if(slot == 0)
						text = m;
					else
						report.otherTextSlots++;
					continue;
				}
				if(!m->active)
					continue;
				if(m->hasTexture){
					char key[32];
					snprintf(key, sizeof(key), "%d|", PawnModelId(m->sourceModel));
					std::map<std::string, int>::iterator it =
						textureIndex.find(key + lowercase(m->txdName) + "|" + lowercase(m->textureName));
					if(it == textureIndex.end()){
						report.unknownTextures++;
						continue;
					}
					texture[slot] = it->second;
				}
				color[slot] = tstudioColor(m->color);
			}
			// Texture Studio's defaults for an object without text.
			int face = 0, size = 9, bold = 1, alignment = 1, fontSize = 24;
			int32 fontColor = (int32)0xFFFFFFFF, backColor = 0;
			std::string objectText;
			if(text){
				int fonts = (int)(sizeof(tstudioFonts)/sizeof(tstudioFonts[0]));
				face = -1;
				for(int f = 0; f < fonts && face < 0; f++)
					if(rw::strcmp_ci(tstudioFonts[f], text->font[0] ? text->font : "Arial") == 0)
						face = f;
				if(face < 0){
					face = 0;
					report.unknownFonts++;
				}
				// FontSizes[]: OBJECT_MATERIAL_SIZE_32x32 (10) .. 512x512 (140)
				size = text->materialSize / 10 - 1;
				size = size < 0 ? 0 : size > 13 ? 13 : size;
				bold = text->bold ? 1 : 0;
				fontColor = tstudioColor(text->textColor);
				backColor = tstudioColor(text->backgroundColor);
				alignment = text->alignment;
				fontSize = text->fontSize;
				bool cut = false;
				objectText = tstudioText(text->text, TSTUDIO_TEXT_LEN, &cut);
				if(cut)
					report.cutTexts++;
			}
			bool overflow = false, cut = false;
			int group = groups.number(properties->group, &overflow);
			if(overflow)
				report.overLimit++;
			std::string note = tstudioText(properties->comment, TSTUDIO_NOTE_LEN, &cut);
			if(cut)
				report.cutTexts++;

			insert.integer(1, (int64)k);
			insert.integer(2, PawnModelId(inst->m_objectId));
			rw::V3d at = NamakaExportPosition(inst, PawnModelId(inst->m_objectId));
			insert.real(3, at.x);
			insert.real(4, at.y);
			insert.real(5, at.z);
			insert.real(6, rx);
			insert.real(7, ry);
			insert.real(8, rz);
			insert.blob(9, compressArray(texture, TSTUDIO_MAX_MATERIALS));
			insert.blob(10, compressArray(color, TSTUDIO_MAX_MATERIALS));
			insert.integer(11, text ? 1 : 0);
			insert.integer(12, face);
			insert.integer(13, size);
			insert.integer(14, bold);
			insert.integer(15, fontColor);
			insert.integer(16, backColor);
			insert.integer(17, alignment);
			insert.integer(18, fontSize);
			insert.text(19, objectText);
			insert.integer(20, group);
			insert.text(21, note);
			insert.real(22, properties->drawDistance > 0.0f ? properties->drawDistance : 300.0);
			if(!insert.run())
				return fail("could not write objects");
			report.objects++;
		}
	}
	{
		Statement insert(db, "INSERT INTO `RemovedBuildings` VALUES(?,?,?,?,?)");
		if(!insert.ok())
			return fail("could not write removed buildings");
		for(const TStudioRemoval &r : removals){
			insert.integer(1, r.model);
			insert.real(2, r.x);
			insert.real(3, r.y);
			insert.real(4, r.z);
			insert.real(5, r.range);
			if(!insert.run())
				return fail("could not write removed buildings");
			report.removals++;
		}
	}
	{
		Statement insert(db, "INSERT INTO `Vehicles` VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)");
		if(!insert.ok())
			return fail("could not write vehicles");
		// No attached objects (Texture Studio's -1), and their offsets.
		int32 noObjects[TSTUDIO_CAR_OBJECTS], zeros[TSTUDIO_CAR_OBJECTS] = {};
		for(int i = 0; i < TSTUDIO_CAR_OBJECTS; i++)
			noObjects[i] = -1;
		std::string objectRefs = compressArray(noObjects, TSTUDIO_CAR_OBJECTS);
		std::string offsets = compressArray(zeros, TSTUDIO_CAR_OBJECTS);
		for(size_t k = 0; k < vehicles.size(); k++){
			ObjectInst *inst = vehicles[k];
			double rx, ry, rz;
			GetPawnExportRotation(inst, &rx, &ry, &rz);
			// A train's angle only says which way it runs (over 180 or not).
			if(IsTrainEngineModel(inst->m_objectId))
				rz = TrainExportAngle((float)rz);
			int32 components[TSTUDIO_CAR_COMPONENTS];
			for(int slot = 0; slot < TSTUDIO_CAR_COMPONENTS; slot++)
				components[slot] = slot < VEHICLE_MOD_SLOTS ? inst->m_vehicleMods[slot] : 0;
			insert.integer(1, (int64)k);
			insert.integer(2, inst->m_objectId);
			insert.integer(3, inst->m_vehicleColor1);
			insert.integer(4, inst->m_vehicleColor2);
			// Texture Studio's "no paintjob" is 3, as ChangeVehiclePaintjob takes it.
			insert.integer(5, inst->m_vehiclePaintjob > 0 ? inst->m_vehiclePaintjob - 1 : 3);
			rw::V3d at = NamakaExportPosition(inst, inst->m_objectId);
			insert.real(6, at.x);
			insert.real(7, at.y);
			insert.real(8, at.z);
			insert.real(9, rz);
			insert.blob(10, compressArray(components, TSTUDIO_CAR_COMPONENTS));
			insert.blob(11, objectRefs);
			for(int c = 12; c <= 17; c++)
				insert.blob(c, offsets);
			insert.integer(18, 0);
			if(!insert.run())
				return fail("could not write vehicles");
			report.vehicles++;
		}
	}
	{
		Statement insert(db, "INSERT INTO `Settings` VALUES(?,?,?,?,?,?,?,?)");
		if(!insert.ok())
			return fail("could not write the settings");
		rw::V3d spawn = { 0.0f, 0.0f, 0.0f };
		if(!objects.empty())
			spawn = objects[0]->m_translation;
		insert.integer(1, TSTUDIO_VERSION);
		insert.integer(2, (int64)time(nil));
		insert.text(3, "Haumea");
		insert.real(4, spawn.x);
		insert.real(5, spawn.y);
		insert.real(6, spawn.z);
		insert.integer(7, interior);
		insert.integer(8, world);
		if(!insert.run())
			return fail("could not write the settings");
	}
	if(sqlite3_exec(db, "COMMIT;", nil, nil, nil) != SQLITE_OK)
		return fail("could not finish the file");
	if(sqlite3_close(db) != SQLITE_OK){
		error = "could not close the file";
		remove(tmp.c_str());
		return -1;
	}
	if(!ReplaceFileWith(tmp.c_str(), path)){
		error = std::string("could not replace ") + path;
		remove(tmp.c_str());
		return -1;
	}
	log("ExportTextureStudioMap: wrote %d object(s), %d vehicle(s), %d removal(s) to %s\n",
		report.objects, report.vehicles, report.removals, path);
	if(reportOut)
		*reportOut = report;
	return report.objects;
}
