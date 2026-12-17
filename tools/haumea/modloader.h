// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef MODLOADER_H
#define MODLOADER_H

#include <stddef.h>

void ModloaderInit(void);
bool ModloaderIsActive(void);
bool BuildModloaderLogicalExportPath(const char *logicalPath, char *dst, size_t size);

// DFF/TXD override: physical disk path, or nil
const char *ModloaderFindOverride(const char *basename, const char *ext);

// Caller must free().
uint8 *ReadLooseFile(const char *path, int *size);

// Physical path for a logical one, or nil
const char *ModloaderRedirectPath(const char *logicalPath);

// For save-back: physical path, or nil for a base game file (default save path).
const char *ModloaderGetSourcePath(const char *logicalPath);

// Winning loose override for an archive entry. archiveLogicalPath is GTA-relative
// (models/gta3.img); entryFilename has its extension (foo.ipl).
const char *ModloaderFindImageEntryOverride(const char *archiveLogicalPath, const char *entryFilename);

// readme-defined gta.dat lines, injected after LoadLevel. Returns count; type is
// "IDE"/"IPL"/"COLFILE"/"IMG"/"CDIMAGE".
struct ModloaderDatEntry { const char *type; const char *logicalPath; };
int ModloaderGetAdditions(ModloaderDatEntry *entries, int maxCount);

#endif
