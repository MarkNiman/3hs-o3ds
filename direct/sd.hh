// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <3ds.h>
#include <cstdio>
#include <cstdint>
#include <string>

namespace direct {
// Only this object creates or deletes temporary files. No path comes from the network.
class Output {
    FS_Archive archive{};
    Handle file = 0;
    bool opened = false, created = false;
    std::string part;
    static FS_Path path(const std::string& s) { return fsMakePath(PATH_ASCII, s.c_str()); }
    static bool failure(std::string& error, const char* where, Result rc) {
        char message[80];
        std::snprintf(message, sizeof message, "%s: 0x%08lX", where, (unsigned long)rc);
        error = message;
        return false;
    }
public:
    std::string final_name;
    Output() = default;
    Output(const Output&) = delete;
    Output& operator=(const Output&) = delete;
    ~Output() {
        if (file) FSFILE_Close(file);
        if (created) FSUSER_DeleteFile(archive, path(part));
        if (opened) FSUSER_CloseArchive(archive);
    }
    bool create(const char* suffix, std::string& error) {
        Result rc = FSUSER_OpenArchive(&archive, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""));
        if (R_FAILED(rc)) return failure(error, "Open SD", rc);
        opened = true;
        for (const char* folder : {"/3ds", "/3ds/3hs-direct", "/3ds/3hs-direct/downloads"}) {
            auto dir = fsMakePath(PATH_ASCII, folder);
            Handle h = 0;
            if (R_SUCCEEDED(FSUSER_OpenDirectory(&h, archive, dir))) FSDIR_Close(h);
            else if (R_FAILED(rc = FSUSER_CreateDirectory(archive, dir, 0)))
                return failure(error, "Create folder", rc);
        }
        char name[90];
        std::snprintf(name, sizeof name, "/3ds/3hs-direct/downloads/%08lX-%04lX.%s",
                      (unsigned long)(osGetTime()/1000), (unsigned long)(svcGetSystemTick() & 65535), suffix);
        final_name = name;
        part = final_name + ".part";
        Handle old = 0;
        if (R_SUCCEEDED(FSUSER_OpenFile(&old, archive, path(final_name), FS_OPEN_READ, 0))) {
            FSFILE_Close(old);
            error = "Output exists. Retry for a new filename.";
            return false;
        }
        rc = FSUSER_CreateFile(archive, path(part), 0, 0);
        if (R_FAILED(rc)) return failure(error, "Create temporary file", rc);
        created = true;
        Handle h = 0;
        rc = FSUSER_OpenFile(&h, archive, path(part), FS_OPEN_WRITE, 0);
        if (R_FAILED(rc)) return failure(error, "Open temporary file", rc);
        file = h;
        return true;
    }
    bool check_size(uint64_t size, std::string& error) {
        if (size > UINT32_MAX) { error = "Above FAT32 file limit"; return false; }
        u64 free = 0;
        Result rc = FSUSER_GetFreeBytes(&free, archive);
        if (R_FAILED(rc)) return failure(error, "Check SD space", rc);
        if (free < size + 1024*1024) { error = "Not enough SD space"; return false; }
        return true;
    }
    int32_t write(const void* src, uint32_t n, uint32_t offset) {
        u32 bytes = 0;
        Result rc = FSFILE_Write(file, &bytes, offset, src, n, 0);
        if (R_FAILED(rc)) return rc;
        return bytes == n ? 0 : -1;
    }
    // Called only after the last write has completed and the writer has joined.
    bool close(bool complete, bool keep, uint32_t expected, std::string& error) {
        if (complete) {
            u64 length = 0;
            Result rc = FSFILE_Flush(file);
            if (R_FAILED(rc)) complete = failure(error, "SD flush", rc);
            else if (R_FAILED(rc = FSFILE_GetSize(file, &length))) complete = failure(error, "SD size", rc);
            else if (!expected || length != expected) { error = "SD length mismatch"; complete = false; }
        }
        Result rc = FSFILE_Close(file);
        file = 0;
        if (R_FAILED(rc)) return failure(error, "SD close", rc);
        if (complete && keep) {
            rc = FSUSER_RenameFile(archive, path(part), archive, path(final_name));
            if (R_FAILED(rc)) return failure(error, "SD rename", rc);
        } else {
            rc = FSUSER_DeleteFile(archive, path(part));
            if (R_FAILED(rc)) return failure(error, "Remove .part", rc);
        }
        created = false;
        return complete;
    }
};
}
