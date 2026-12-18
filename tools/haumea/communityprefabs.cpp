// SPDX-License-Identifier: GPL-2.0-or-later
#include "haumea.h"
#include "communityprefabs.h"
#include "updater.h"
#include "updatecore.h"
#include "simplejson.h"
#include "telemetry.h"
#include "versionutil.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#endif

namespace {

const char *DEFAULT_URL = "https://raw.githubusercontent.com/Haumea-Team/prefabs/main/";
const char *SUBMIT_URL = "https://github.com/Haumea-Team/prefabs/issues/new";
// Where Share sends a prefab: the reports server, which opens the review
// issue itself, so no one needs a GitHub account (haumea-telemetry's
// /haumea/prefabs).
const char *SEND_URL = "https://reports.itsneufox.xyz/haumea/prefabs";
const size_t MAX_PREFAB_BYTES = 512 * 1024;	// 256 objects with every material are far less
const int MAX_PREFABS = 2000;

std::atomic<int> gState(COMMUNITY_IDLE);
std::atomic<bool> gChanged(false);
std::mutex gLock;
std::string gMessage;
std::map<std::string, std::string> gAuthors;	// file path -> author
bool gAuthorsRead;

std::string
baseUrl(void)
{
	const char *env = getenv("HAUMEA_PREFABS_URL");
	std::string url = env && env[0] ? env : DEFAULT_URL;
	if(url.back() != '/')
		url += '/';
	return url;
}

// A path in the index: folders and a name, nothing that leaves the folder.
bool
safeRelativePath(const std::string &p)
{
	if(p.empty() || p.size() > 200 || p[0] == '/' || p[0] == '\\' || p.find("..") != std::string::npos ||
	   p.find(':') != std::string::npos || p.find('\\') != std::string::npos)
		return false;
	if(p.size() < 8 || p.compare(p.size() - 7, 7, ".haumea") != 0)
		return false;
	for(unsigned char c : p)
		if(!(isalnum(c) || c == '_' || c == '-' || c == ' ' || c == '.' || c == '/'))
			return false;
	// Every part a plain name: no empty part, none starting with a dot.
	size_t start = 0;
	while(start <= p.size()){
		size_t end = p.find('/', start);
		if(end == std::string::npos)
			end = p.size();
		if(end == start || p[start] == '.')
			return false;
		start = end + 1;
	}
	return true;
}

// The path in a URL: spaces and the like percent-encoded, slashes kept.
std::string
urlPath(const std::string &p)
{
	static const char hex[] = "0123456789ABCDEF";
	std::string out;
	for(unsigned char c : p){
		if(isalnum(c) || c == '/' || c == '-' || c == '_' || c == '.')
			out += (char)c;
		else{
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 15];
		}
	}
	return out;
}

// Every file under dir (relative paths), for removing what the index dropped.
void
listFiles(const std::string &dir, const std::string &rel, std::vector<std::string> &out, int depth)
{
	if(depth > 6)
		return;
	std::vector<std::pair<std::string, bool>> entries;
#ifdef _WIN32
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
	if(h == INVALID_HANDLE_VALUE)
		return;
	do entries.push_back({ fd.cFileName, (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 });
	while(FindNextFileA(h, &fd));
	FindClose(h);
#else
	DIR *d = opendir(dir.c_str());
	if(d == nil)
		return;
	while(struct dirent *e = readdir(d))
		entries.push_back({ e->d_name, UpdateIsDirectory(dir + "/" + e->d_name) });
	closedir(d);
#endif
	for(const auto &e : entries){
		if(e.first == "." || e.first == "..")
			continue;
		std::string r = rel.empty() ? e.first : rel + "/" + e.first;
		if(e.second)
			listFiles(dir + "/" + e.first, r, out, depth + 1);
		else
			out.push_back(r);
	}
}

void
setResult(int state, const std::string &message)
{
	{
		std::lock_guard<std::mutex> lock(gLock);
		gMessage = message;
		gAuthorsRead = false;
	}
	gChanged = true;
	gState = state;
}

void
worker(std::string dir, std::string base)
{
	std::string error, json;
	std::string indexPart = dir + "/index.json.part";
	if(!UpdateMakeDirs(dir + "/files") || !HttpDownload(base + "index.json", indexPart, &error) ||
	   !UpdateReadFile(indexPart, &json)){
		remove(indexPart.c_str());
		setResult(COMMUNITY_FAILED, error.empty() ? "could not read the community index" : error);
		return;
	}
	HaumeaJson::Json root;
	HaumeaJson::JsonParser parser = { json.data(), json.data() + json.size() };
	const HaumeaJson::Json *list = nil;
	if(parser.value(root) && root.type == HaumeaJson::Json::OBJ)
		list = root.get("prefabs");
	if(list == nil || list->type != HaumeaJson::Json::ARR){
		remove(indexPart.c_str());
		setResult(COMMUNITY_FAILED, "the community index is not valid");
		return;
	}
	std::set<std::string> keep;
	int fetched = 0, skipped = 0;
	for(const HaumeaJson::Json &item : list->items){
		if((int)keep.size() >= MAX_PREFABS)
			break;
		std::string file = item.text("file"), sum = item.text("sha256");
		// Each file needs its checksum: without it, nothing says it's the one reviewed.
		if(!safeRelativePath(file) || sum.size() != 64){
			skipped++;
			continue;
		}
		std::string target = dir + "/files/" + file, data;
		// Already here and the same: nothing to fetch.
		std::string have;
		if(Sha256File(target, &have) && have == sum){
			keep.insert(file);
			fetched++;
			continue;
		}
		std::string part = target + ".part";
		size_t slash = target.find_last_of('/');
		UpdateMakeDirs(target.substr(0, slash));
		std::string fileError;
		bool ok = HttpDownload(base + urlPath(file), part, &fileError) && UpdateReadFile(part, &data) &&
			data.size() <= MAX_PREFAB_BYTES && data.compare(0, 13, "HAUMEA_PREFAB") == 0 &&
			Sha256Hex(data.data(), data.size()) == sum;
		if(ok && UpdateMoveFile(part, target)){
			keep.insert(file);
			fetched++;
		}else{
			remove(part.c_str());
			skipped++;
		}
	}
	// What the index no longer lists goes (a prefab taken down after review).
	std::vector<std::string> present;
	listFiles(dir + "/files", "", present, 0);
	for(const std::string &rel : present)
		if(!keep.count(rel))
			remove((dir + "/files/" + rel).c_str());
	UpdateMoveFile(indexPart, dir + "/index.json");
	char message[128];
	if(skipped)
		snprintf(message, sizeof(message), "%d prefab(s), %d skipped", fetched, skipped);
	else
		snprintf(message, sizeof(message), "%d prefab(s)", fetched);
	setResult(COMMUNITY_DONE, message);
}

void
readAuthors(void)
{
	gAuthorsRead = true;
	gAuthors.clear();
	std::string dir = CommunityPrefabsDir(), json;
	if(dir.empty() || !UpdateReadFile(dir + "/index.json", &json))
		return;
	HaumeaJson::Json root;
	HaumeaJson::JsonParser parser = { json.data(), json.data() + json.size() };
	if(!parser.value(root) || root.type != HaumeaJson::Json::OBJ)
		return;
	const HaumeaJson::Json *list = root.get("prefabs");
	if(list == nil || list->type != HaumeaJson::Json::ARR)
		return;
	for(const HaumeaJson::Json &item : list->items){
		std::string file = item.text("file");
		if(safeRelativePath(file))
			gAuthors[dir + "/files/" + file] = item.text("author");
	}
}

std::string
urlEncode(const std::string &s)
{
	static const char hex[] = "0123456789ABCDEF";
	std::string out;
	for(unsigned char c : s){
		if(isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
			out += (char)c;
		else{
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 15];
		}
	}
	return out;
}

}	// namespace

std::string
CommunityPrefabsDir(void)
{
	char path[1024];
	return GetHaumeaDataPath(path, sizeof(path), "community_prefabs") ? path : "";
}

void
CommunityPrefabsRefresh(void)
{
	int idle = gState;
	if(idle == COMMUNITY_RUNNING)
		return;
	std::string dir = CommunityPrefabsDir();
	if(dir.empty()){
		setResult(COMMUNITY_FAILED, "no config folder");
		return;
	}
	{
		std::lock_guard<std::mutex> lock(gLock);
		gMessage.clear();
	}
	gState = COMMUNITY_RUNNING;
	std::thread(worker, dir, baseUrl()).detach();
}

int
CommunityPrefabsState(std::string *message)
{
	int state = gState;
	if(message){
		std::lock_guard<std::mutex> lock(gLock);
		*message = gMessage;
	}
	return state;
}

bool
CommunityPrefabsTakeChanged(void)
{
	return gChanged.exchange(false);
}

std::string
CommunityPrefabAuthor(const std::string &path)
{
	std::lock_guard<std::mutex> lock(gLock);
	if(!gAuthorsRead)
		readAuthors();
	std::map<std::string, std::string>::iterator it = gAuthors.find(path);
	return it == gAuthors.end() ? "" : it->second;
}

std::string
CommunityPrefabSubmitUrl(const std::string &name, const std::string &text)
{
	std::string body = "**Name:** " + name + "\n**Where it fits (street, park, interior...):** \n"
		"**Tags:** \n\n";
	// A small one goes in the page; a big one is pasted from the clipboard
	// (addresses past about 8 KB are refused).
	std::string inPage = body + "```\n" + text + "```\n";
	if(urlEncode(inPage).size() < 6000)
		body = inPage;
	else
		body += "The prefab file is on your clipboard: paste it below, between ``` lines.\n\n```\n\n```\n";
	return std::string(SUBMIT_URL) + "?labels=prefab&title=" + urlEncode("Prefab: " + name) + "&body=" + urlEncode(body);
}

bool
CommunityPrefabShareable(const std::string &path, std::string *text, std::string *error)
{
	if(!UpdateReadFile(path, text) || text->compare(0, 13, "HAUMEA_PREFAB") != 0){
		*error = "could not read the prefab";
		return false;
	}
	// A workspace's custom models (negative ids) aren't in anyone else's game.
	if(text->size() > 256*1024){
		*error = "it is too big (over 256 KB)";
		return false;
	}
	size_t at = 0;
	while(at < text->size()){
		size_t end = text->find('\n', at);
		std::string line = text->substr(at, end == std::string::npos ? std::string::npos : end - at);
		at = end == std::string::npos ? text->size() : end + 1;
		int model = 0, index, slot, source;
		bool custom = (sscanf(line.c_str(), "%d,", &model) == 1 && model < 0) ||
			(sscanf(line.c_str(), "material %d %d %d", &index, &slot, &source) == 3 && source < 0);
		if(custom){
			*error = "it uses custom models, which other people don't have";
			return false;
		}
	}
	return true;
}

namespace {

std::atomic<int> gSendState(COMMUNITY_IDLE);
std::atomic<int> gSendStatus(0);

std::string
jsonString(const std::string &s)
{
	std::string out = "\"";
	for(unsigned char c : s){
		if(c == '"' || c == '\\'){
			out += '\\';
			out += (char)c;
		}else if(c < 0x20){
			char esc[8];
			snprintf(esc, sizeof(esc), "\\u%04x", c);
			out += esc;
		}else
			out += (char)c;
	}
	return out + "\"";
}

// The server takes a version like 1.1.1.439 or none.
std::string
plainVersion(void)
{
	std::string v = HaumeaFullVersion();
	int dots = 0;
	for(char c : v){
		if(c == '.')
			dots++;
		else if(!isdigit((unsigned char)c))
			return "";
	}
	return dots == 3 ? v : "";
}

}

bool
CommunityPrefabSend(const CommunityPrefabSubmission &sub, std::string *error)
{
	if(gSendState == COMMUNITY_RUNNING){
		*error = "one is being sent";
		return false;
	}
	std::string text;
	if(!CommunityPrefabShareable(sub.path, &text, error))
		return false;
	const char *env = getenv("HAUMEA_PREFABS_SUBMIT_URL");
	std::string url = env && env[0] ? env : SEND_URL;
	if(!TelemetryUrlAllowed(url, env && env[0])){
		*error = "the address isn't https";
		return false;
	}
	std::string body = "{\"name\":" + jsonString(sub.name) + ",\"place\":" + jsonString(sub.place) +
		",\"tags\":" + jsonString(sub.tags) + ",\"author\":" + jsonString(sub.author);
	std::string version = plainVersion();
	if(!version.empty())
		body += ",\"version\":" + jsonString(version);
	body += ",\"prefab\":" + jsonString(text) + "}";
	gSendState = COMMUNITY_RUNNING;
	std::thread([url, body](){
		gSendStatus = TelemetryPostJson(url, body);
		int status = gSendStatus;
		gSendState = status >= 200 && status < 300 ? COMMUNITY_DONE : COMMUNITY_FAILED;
	}).detach();
	return true;
}

int
CommunityPrefabSendState(std::string *message)
{
	int state = gSendState;
	if(state == COMMUNITY_FAILED && message){
		int status = gSendStatus;
		*message = status == 0 ? "no connection" :
			status == 429 ? "too many at once: try again in a minute" :
			status == 503 ? "enough prefabs arrived today: try again tomorrow" :
			status == 400 ? "the server didn't take it" :
			"the server answered " + std::to_string(status);
	}
	if(state == COMMUNITY_DONE || state == COMMUNITY_FAILED)
		gSendState = COMMUNITY_IDLE;	// reported once
	return state;
}

bool
CommunityPrefabShareOnGitHub(const std::string &path, const std::string &name, std::string *error)
{
	std::string text;
	if(!CommunityPrefabShareable(path, &text, error))
		return false;
	ImGui::SetClipboardText(text.c_str());
	std::string url = CommunityPrefabSubmitUrl(name, text);
	ImGuiPlatformIO &platform = ImGui::GetPlatformIO();
	if(platform.Platform_OpenInShellFn)
		platform.Platform_OpenInShellFn(ImGui::GetCurrentContext(), url.c_str());
	return true;
}
