// Namaka's mark: objects and vehicles Namaka placed or changed go into the
// files (Pawn and Texture Studio's .db) with each coordinate's millimetre
// digit even or odd as a keyed hash of the model, the axis and the rest of
// the number says. Nothing moves by more than a millimetre, the editor keeps
// its own positions, and a file read back and saved again keeps the mark.
// A map where most such entries carry it was made with Namaka; any one
// entry carries it by chance one time in eight. --namaka-check counts them.
#include "haumea.h"
#include "monocypher/monocypher.h"
#include "sqlite3/sqlite3.h"
#include <cmath>
#include <string>
#include <vector>

#ifndef HAUMEA_MARK_KEY
#define HAUMEA_MARK_KEY "haumea-development-mark"
#endif

// Past this a float no longer holds every millimetre: such axes are left as they are.
static const double MARK_LIMIT = 8000.0;

static int
markBit(int model, int axis, long long pair)
{
	char message[64];
	int n = snprintf(message, sizeof(message), "namaka-mark-1|%d|%d|%lld", model, axis, pair);
	static const char key[] = HAUMEA_MARK_KEY;
	uint8_t hash[16];
	crypto_blake2b_keyed(hash, sizeof(hash), (const uint8_t*)key, sizeof(key) - 1, (const uint8_t*)message, (size_t)n);
	return hash[0] & 1;
}

// The millimetre count, split into the pair it falls in and which of the two.
static long long
millimetres(double v)
{
	return llround(v * 1000.0);
}

static float
markAxis(float v, int model, int axis)
{
	if(!(fabs((double)v) < MARK_LIMIT))
		return v;
	long long mm = millimetres(v);
	long long pair = (mm - (mm & 1)) / 2;	// floor(mm / 2), negatives too
	return (float)((double)(2*pair + markBit(model, axis, pair)) / 1000.0);
}

// Whether a coordinate read from a file has the mark (-1: too far out to say).
static int
axisMarked(double v, int model, int axis)
{
	if(!(fabs(v) < MARK_LIMIT))
		return -1;
	long long mm = millimetres(v);
	long long pair = (mm - (mm & 1)) / 2;
	return (int)(mm & 1) == markBit(model, axis, pair);
}

rw::V3d
NamakaExportPosition(const ObjectInst *inst, int model)
{
	rw::V3d p = inst->m_translation;
	if(!GetObjectPawnProperties(inst)->namaka)
		return p;
	p.x = markAxis(p.x, model, 0);
	p.y = markAxis(p.y, model, 1);
	p.z = markAxis(p.z, model, 2);
	return p;
}

// ---- --namaka-check <file.pwn|file.db> -------------------------------------

struct MarkEntry { int model; double x, y, z; };

static void
readPawnEntries(const char *path, std::vector<MarkEntry> &entries)
{
	FILE *f = fopen(path, "rb");
	if(f == nil)
		return;
	static const char *calls[] = { "CreateDynamicObject(", "CreateObject(", "AddStaticVehicleEx(",
		"AddStaticVehicle(", "CreateVehicle(" };
	char line[4096];
	while(fgets(line, sizeof(line), f))
		for(const char *call : calls){
			const char *at = strstr(line, call);
			// Not the tail of a longer name (CreatePlayerObject, ...).
			if(at == nil || (at > line && (isalnum((unsigned char)at[-1]) || at[-1] == '_')))
				continue;
			MarkEntry e;
			if(sscanf(at + strlen(call), " %d , %lf , %lf , %lf", &e.model, &e.x, &e.y, &e.z) == 4)
				entries.push_back(e);
			break;
		}
	fclose(f);
}

static void
readDbEntries(const char *path, std::vector<MarkEntry> &entries)
{
	sqlite3 *db = nil;
	if(sqlite3_open_v2(path, &db, SQLITE_OPEN_READONLY, nil) != SQLITE_OK){
		sqlite3_close(db);
		return;
	}
	static const char *queries[] = {
		"SELECT ModelID, xPos, yPos, zPos FROM Objects",
		"SELECT CarModel, CarSpawnX, CarSpawnY, CarSpawnZ FROM Vehicles",
	};
	for(const char *query : queries){
		sqlite3_stmt *st = nil;
		if(sqlite3_prepare_v2(db, query, -1, &st, nil) != SQLITE_OK)
			continue;
		while(sqlite3_step(st) == SQLITE_ROW){
			// Texture Studio keeps them as floats: read them back as such.
			MarkEntry e = { sqlite3_column_int(st, 0), (float)sqlite3_column_double(st, 1),
				(float)sqlite3_column_double(st, 2), (float)sqlite3_column_double(st, 3) };
			entries.push_back(e);
		}
		sqlite3_finalize(st);
	}
	sqlite3_close(db);
}

// The chance of at least `hits` of `n` by luck, each one in eight.
static double
chanceAtLeast(int hits, int n)
{
	double total = 0.0;
	for(int k = hits; k <= n; k++)
		total += exp(lgamma(n + 1.0) - lgamma(k + 1.0) - lgamma(n - k + 1.0) +
			k*log(1.0/8.0) + (n - k)*log(7.0/8.0));
	return std::min(total, 1.0);
}

int
NamakaMarkCommandLine(int argc, char **argv)
{
	for(int i = 1; i < argc; i++){
		if(strcmp(argv[i], "--namaka-check") != 0)
			continue;
		if(i + 1 >= argc){
			fprintf(stderr, "--namaka-check <map.pwn|map.db>\n");
			return 2;
		}
		const char *path = argv[i + 1];
		std::vector<MarkEntry> entries;
		size_t len = strlen(path);
		if(len > 3 && (strcmp(path + len - 3, ".db") == 0 || strcmp(path + len - 3, ".DB") == 0))
			readDbEntries(path, entries);
		else
			readPawnEntries(path, entries);
		int counted = 0, marked = 0;
		for(const MarkEntry &e : entries){
			int x = axisMarked(e.x, e.model, 0), y = axisMarked(e.y, e.model, 1), z = axisMarked(e.z, e.model, 2);
			if(x < 0 || y < 0 || z < 0)
				continue;
			counted++;
			if(x && y && z)
				marked++;
		}
		printf("%s: %d of %d objects and vehicles carry Namaka's mark", path, marked, counted);
		if(counted > 0)
			printf(" (by chance about %d; the odds of %d or more by chance: %.3g)", (counted + 4) / 8, marked,
				chanceAtLeast(marked, counted));
		printf("\n");
		return 0;
	}
	return -1;
}
