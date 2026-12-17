#pragma once

// Updater core without ImGui or editor state, so the command-line modes
// (--update-check/-install/-rollback) and tests run the banner's code.

#include <string>
#include <vector>
#include "versionutil.h"

// ---- SHA-256 ----

std::string Sha256Hex(const void *data, size_t size);
bool Sha256File(const std::string &path, std::string *hex);

// ---- Releases (GitHub's /releases JSON) ----

struct UpdateAsset {
	std::string name;
	std::string url;
	long long size = 0;
};

struct UpdateRelease {
	std::string tag;	// v1.0.0.57-production
	std::string version;	// 1.0.0.57
	std::string body;	// the CHANGELOG section
	std::string pageUrl;
	HaumeaVersion parsed;
	std::vector<UpdateAsset> assets;
	const UpdateAsset *Find(const char *name) const;
};

// Newest release on channels (beta follows "beta" and "production") that is
// newer than current and not skipVersion. allowEqual accepts the same version
// (an official build replacing a CI build of that commit); allowOlder accepts
// an older one (manual downgrade). false with no error when none; *error set
// on bad JSON.
bool UpdatePickRelease(const std::string &json, const std::vector<std::string> &channels,
	const HaumeaVersion &current, const char *skipVersion, bool allowOlder, bool allowEqual,
	UpdateRelease *out, std::string *error);

// Parses sha256sum's "<hex>  <name>" lines: lowercase hex for name.
bool UpdateSumFor(const std::string &sums, const char *name, std::string *hex);

// This platform's bundle asset name, or nil if not installable (the banner
// only links to the release).
const char *UpdateBundleName(void);

// ---- Unpacking ----

// Unpacks into dir (must not exist): regular files and folders only, no "..",
// at most maxBytes. Anything else is an error and dir is removed.
bool UpdateUnpackTarGz(const std::string &archive, const std::string &dir, size_t maxBytes, std::string *error);

// ---- Manifests ----

// MANIFEST: "<sha256>  <relative path>" per shipped file. Only these paths are
// ever written, moved or removed in the install folder.
struct ManifestEntry {
	std::string path;
	std::string sha256;
};
bool UpdateReadManifest(const std::string &file, std::vector<ManifestEntry> *out, std::string *error);

// ---- Installing ----

struct UpdateInstallResult {
	std::vector<std::string> keptLocal;	// edited files kept as <file>.local
	int replaced = 0, added = 0, removed = 0;
};

// Installs staged (with its MANIFEST) into installDir. Files listed by the old
// (installDir/.haumea-manifest) or new manifest move into
// installDir/.haumea-previous first, journaled, so UpdateRollback restores
// exactly. Nothing outside the two manifests is touched.
bool UpdateInstall(const std::string &staged, const std::string &installDir, UpdateInstallResult *result,
	std::string *error);
// Undoes the last UpdateInstall from its journal.
bool UpdateRollback(const std::string &installDir, std::string *error);
bool UpdateCanRollback(const std::string &installDir);

// ---- Files ----

bool UpdateFileExists(const std::string &path);
bool UpdateIsDirectory(const std::string &path);
bool UpdateMakeDirs(const std::string &path);
bool UpdateReadFile(const std::string &path, std::string *out);
bool UpdateWriteFile(const std::string &path, const std::string &data);
// Replaces dst; works on a running executable (Windows and Linux allow renaming it).
bool UpdateMoveFile(const std::string &src, const std::string &dst);
bool UpdateRemoveTree(const std::string &path);
bool UpdateDirWritable(const std::string &dir);
