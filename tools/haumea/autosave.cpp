// SPDX-License-Identifier: GPL-2.0-or-later
#include "haumea.h"
#include "autosave.h"
#include "documentxml.h"
#include "radarart.h"
#include "updatecore.h"
#include <unordered_map>
#include <unordered_set>
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#endif

using EditorXML::Node;

struct BaseElement { uint64 state; uint32 documentId; };
static std::unordered_map<int32, BaseElement> gBaseElements;
static std::string gBasePath, gBaseHash;	// empty for no base

static uint64
mix(uint64 h, const void *data, size_t size)
{
	const uint8 *p = (const uint8*)data;
	for(; size >= 8; p += 8, size -= 8){
		uint64 word;
		memcpy(&word, p, 8);
		h = (h ^ word) * 0x9E3779B97F4A7C15ull;
		h ^= h >> 32;
	}
	uint64 last = size;
	memcpy(&last, p, size);
	h = (h ^ last ^ (uint64)size << 56) * 0x9E3779B97F4A7C15ull;
	return h ^ h >> 32;
}

// The map's own live elements, and the GTA buildings it changed or hides.
static bool
isMapElement(ObjectInst *inst)
{
	if(IsRadarArtStandIn(inst))
		return false;
	if(!IsPawnWorldObject(inst))
		return !inst->m_isDeleted;
	if(!inst->m_isDeleted && !inst->m_isDirty && !inst->m_editorHidden && !inst->m_pawnProperties &&
	   !inst->m_materialOverrides)
		return false;
	return inst->m_editorHidden || inst->m_pawnProperties || PawnObjectNeedsExport(inst);
}

// Everything of an element the map's XML keeps. Compared rather than trusting
// m_changeSeq: hiding an object, for one, doesn't stamp it.
static uint64
elementState(const ObjectInst *inst)
{
	uint64 h = 1;
	int values[] = { inst->m_objectId, inst->m_area, inst->m_isDeleted, inst->m_editorHidden,
		inst->m_hasSourceDegrees, inst->m_lod ? inst->m_lod->m_id : -1 };
	h = mix(h, values, sizeof(values));
	h = mix(h, &inst->m_translation, sizeof(inst->m_translation));
	h = mix(h, &inst->m_rotation, sizeof(inst->m_rotation));
	if(inst->m_hasSourceDegrees){
		h = mix(h, inst->m_sourceDegrees, sizeof(inst->m_sourceDegrees));
		h = mix(h, &inst->m_sourceRotation, sizeof(inst->m_sourceRotation));
	}
	if(inst->m_pawnProperties)
		h = mix(h, inst->m_pawnProperties, sizeof(*inst->m_pawnProperties));
	if(inst->m_isVehicle){
		VehicleState vehicle = GetVehicleState(inst);
		h = mix(h, &vehicle, sizeof(vehicle));
	}
	for(int slot = 0; inst->m_materialOverrides && slot < MAX_PAWN_MATERIALS; slot++){
		const ObjectMaterialOverride &m = inst->m_materialOverrides[slot];
		if(m.active || m.textEnabled){
			h = mix(h, &slot, sizeof(slot));
			h = mix(h, &m, sizeof(m));
		}
	}
	return h;
}

static std::string
baseFile(const std::string &dir, const std::string &hash)
{
	return dir + "/base/" + hash + ".pwn";
}

static bool
writeFile(const std::string &path, const std::string &bytes)
{
	if(!EnsureParentDirectoriesForPath(path.c_str()))
		return false;
	std::string temporary = path + ".tmp";
	FILE *f = fopen(temporary.c_str(), "wb");
	if(f == nil)
		return false;
	bool ok = fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
	ok = fclose(f) == 0 && ok;
#ifdef _WIN32
	ok = ok && MoveFileExA(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING);
#else
	ok = ok && rename(temporary.c_str(), path.c_str()) == 0;
#endif
	if(!ok)
		remove(temporary.c_str());
	return ok;
}

// Whether the .xml says it belongs to the .pwn with this hash: an attribute of
// the first element, so a large map isn't parsed to find out.
static bool
xmlBelongsTo(const std::string &xml, const std::string &hash)
{
	size_t at = xml.find("<haumea");
	size_t end = at == std::string::npos ? at : xml.find('>', at);
	return end != std::string::npos &&
		xml.substr(at, end - at).find("pawn-sha256=\"" + hash + "\"") != std::string::npos;
}

static std::string
directoryOf(const std::string &path)
{
	size_t slash = path.find_last_of("/\\");
	return slash == std::string::npos ? "." : path.substr(0, slash);
}

void
AutosaveClearBase(void)
{
	gBaseElements.clear();
	gBasePath.clear();
	gBaseHash.clear();
}

void
AutosaveSetBase(const char *pawnPath)
{
	AutosaveClearBase();
	std::string pawn, error;
	if(pawnPath == nil || pawnPath[0] == '\0' || !EditorXML::ReadFile(pawnPath, &pawn, &error))
		return;
	std::string hash = Sha256Hex(pawn.data(), pawn.size());
	char head[4096];
	FILE *f = fopen(EditorXML::Sidecar(pawnPath).c_str(), "rb");
	if(f == nil)
		return;
	size_t n = fread(head, 1, sizeof(head), f);
	fclose(f);
	if(!xmlBelongsTo(std::string(head, n), hash))
		return;
	gBasePath = pawnPath;
	gBaseHash = hash;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		if(isMapElement(inst))
			gBaseElements[inst->m_id] = { elementState(inst), inst->m_editorDocumentId };
	}
}

// Keeps a copy of the base: the map's own files change with its next save.
static bool
copyBase(const std::string &dir)
{
	std::string copy = baseFile(dir, gBaseHash), pawn, xml, error;
	FILE *f = fopen(EditorXML::Sidecar(copy).c_str(), "rb");	// written last
	if(f){
		fclose(f);
		return true;
	}
	return EditorXML::ReadFile(gBasePath, &pawn, &error) && Sha256Hex(pawn.data(), pawn.size()) == gBaseHash &&
		EditorXML::ReadFile(EditorXML::Sidecar(gBasePath), &xml, &error) && xmlBelongsTo(xml, gBaseHash) &&
		writeFile(copy, pawn) && writeFile(EditorXML::Sidecar(copy), xml);
}

bool
AutosaveWriteChanges(const std::string &path, int *numChanged)
{
	if(gBaseHash.empty() || !copyBase(directoryOf(path)))
		return false;
	EndTexturePreview();	// a texture being tried isn't part of the map
	std::vector<ObjectInst*> changed;
	std::unordered_set<int32> present;
	for(CPtrNode *p = instances.first; p; p = p->next){
		ObjectInst *inst = (ObjectInst*)p->item;
		auto base = gBaseElements.find(inst->m_id);
		if(base != gBaseElements.end() && base->second.documentId != inst->m_editorDocumentId)
			base = gBaseElements.end();	// a new element with a deleted one's number
		if(!isMapElement(inst)){
			// A GTA building put back as it was is written as it is now.
			if(base != gBaseElements.end() && IsPawnWorldObject(inst)){
				present.insert(inst->m_id);
				changed.push_back(inst);
			}
			continue;
		}
		if(base != gBaseElements.end())
			present.insert(inst->m_id);
		if(base == gBaseElements.end() || base->second.state != elementState(inst))
			changed.push_back(inst);
	}
	Node root = BuildMapXMLChanges(changed);
	root.set("base", gBaseHash);
	Node &removed = root.add("removed");
	int numRemoved = 0;
	for(const auto &base : gBaseElements)
		if(!present.count(base.first) && base.second.documentId){
			removed.add("object").set("id", base.second.documentId);
			numRemoved++;
		}
	if(numChanged)
		*numChanged = (int)changed.size() + numRemoved;
	return writeFile(path, EditorXML::Serialize(root));
}

bool
IsAutosaveChanges(const std::string &path)
{
	static const std::string extension = ".changes";
	return path.size() > extension.size() &&
		path.compare(path.size() - extension.size(), extension.size(), extension) == 0;
}

bool
AutosaveRebuild(const std::string &path, const std::string &pawnPath, std::string *error)
{
	std::string bytes, pawn, xml;
	Node changes, document;
	if(!EditorXML::ReadFile(path, &bytes, error) || !EditorXML::Parse(bytes, &changes, error))
		return false;
	std::string hash = changes.get("base"), base = baseFile(directoryOf(path), hash);
	if(hash.size() != 64 || hash.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos){
		*error = "Not an autosave: " + path;
		return false;
	}
	if(!EditorXML::ReadFile(base, &pawn, error) || Sha256Hex(pawn.data(), pawn.size()) != hash){
		*error = "The map this autosave builds on is missing: " + base;
		return false;
	}
	if(EditorXML::ReadDocument(base, pawn, "map", &document, error) != 1){
		*error = "The map this autosave builds on is damaged: " + base;
		return false;
	}
	return MergeMapXMLChanges(document, changes, error) &&
		EditorXML::WriteDocument(pawnPath, pawn, std::move(document), error);
}

static std::vector<std::string>
filesIn(const std::string &dir)
{
	std::vector<std::string> names;
#ifdef _WIN32
	WIN32_FIND_DATAA entry;
	HANDLE handle = FindFirstFileA((dir + "\\*").c_str(), &entry);
	if(handle != INVALID_HANDLE_VALUE){
		do
			names.push_back(entry.cFileName);
		while(FindNextFileA(handle, &entry));
		FindClose(handle);
	}
#else
	if(DIR *d = opendir(dir.c_str())){
		while(dirent *entry = readdir(d))
			names.push_back(entry->d_name);
		closedir(d);
	}
#endif
	return names;
}

void
AutosaveRemoveUnusedBases(const std::string &dir)
{
	std::unordered_set<std::string> used;
	if(!gBaseHash.empty())
		used.insert(gBaseHash);
	for(const std::string &name : filesIn(dir)){
		if(!IsAutosaveChanges(name))
			continue;
		char head[4096];
		size_t n = 0;
		if(FILE *f = fopen((dir + "/" + name).c_str(), "rb")){
			n = fread(head, 1, sizeof(head), f);
			fclose(f);
		}
		std::string text(head, n);
		size_t at = text.find(" base=\"");
		if(at == std::string::npos)
			return;	// unreadable: it may need any of them
		used.insert(text.substr(at + 7, 64));
	}
	for(const std::string &name : filesIn(dir + "/base"))
		if(name.size() > 64 && name[64] == '.' && !used.count(name.substr(0, 64)))
			remove((dir + "/base/" + name).c_str());
}
