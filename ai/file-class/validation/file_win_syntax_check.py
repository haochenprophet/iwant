#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Windows-branch syntax/type check for the file-tree integration (Linux host).

Compiles src/file/file.cpp and src/file/fileTree.cpp with WINDOWS_OS=1 against
minimal Win32 stub headers and the shared validation stub. This is a
syntax/type gate only (it does not run Windows binaries); the real MSVC build
is wired through winIwant/file/file/file.vcxproj + src/tree entries.
"""
import os
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
SRC = os.path.join(ROOT, "src")
STUB = os.path.join(HERE, "stub")

WIN_H = r'''#ifndef IWANT_FILE_WIN_STUB_WINDOWS_H
#define IWANT_FILE_WIN_STUB_WINDOWS_H
#include <cstddef>
#include <cstdint>
typedef unsigned long DWORD;
typedef int BOOL;
typedef void *HANDLE;
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define TRUE 1
#define FALSE 0
#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_FILE_EXISTS 80
#define ERROR_ALREADY_EXISTS 183
#define ERROR_NO_MORE_FILES 18
#define FILE_ATTRIBUTE_READONLY 0x1
#define FILE_ATTRIBUTE_HIDDEN 0x2
#define FILE_ATTRIBUTE_SYSTEM 0x4
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400
#define FILE_READ_ATTRIBUTES 0x80
#define FILE_WRITE_ATTRIBUTES 0x100
#define FILE_WRITE_DATA 0x2
#define FILE_SHARE_READ 0x1
#define FILE_SHARE_WRITE 0x2
#define FILE_SHARE_DELETE 0x4
#define GENERIC_WRITE 0x40000000
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_FLAG_BACKUP_SEMANTICS 0x02000000
#define FILE_FLAG_OPEN_REPARSE_POINT 0x00200000
#define FILE_NAME_NORMALIZED 0x0
#define VOLUME_NAME_DOS 0x0
#define MOVEFILE_REPLACE_EXISTING 0x1
#define MOVEFILE_WRITE_THROUGH 0x8
typedef struct { DWORD dwLowDateTime; DWORD dwHighDateTime; } FILETIME;
typedef struct { DWORD dwFileAttributes; FILETIME ftCreationTime; FILETIME ftLastAccessTime; FILETIME ftLastWriteTime; DWORD dwVolumeSerialNumber; DWORD nFileSizeHigh; DWORD nFileSizeLow; DWORD nNumberOfLinks; DWORD nFileIndexHigh; DWORD nFileIndexLow; } BY_HANDLE_FILE_INFORMATION;
typedef struct { DWORD dwFileAttributes; FILETIME ftCreationTime; FILETIME ftLastAccessTime; FILETIME ftLastWriteTime; DWORD nFileSizeHigh; DWORD nFileSizeLow; DWORD dwReserved0; DWORD dwReserved1; char cFileName[260]; char cAlternateFileName[14]; } WIN32_FIND_DATAA;
#ifdef __cplusplus
extern "C" {
#endif
DWORD GetLastError(void);
DWORD GetCurrentProcessId(void);
DWORD GetFileAttributesA(const char *path);
BOOL SetFileAttributesA(const char *path, DWORD attrs);
HANDLE CreateFileA(const char *path, DWORD access, DWORD share, void *sec, DWORD disp, DWORD flags, HANDLE tmpl);
BOOL GetFileInformationByHandle(HANDLE h, BY_HANDLE_FILE_INFORMATION *info);
BOOL CloseHandle(HANDLE h);
HANDLE FindFirstFileA(const char *pattern, WIN32_FIND_DATAA *data);
BOOL FindNextFileA(HANDLE h, WIN32_FIND_DATAA *data);
BOOL FindClose(HANDLE h);
DWORD GetFinalPathNameByHandleA(HANDLE h, char *buf, DWORD size, DWORD flags);
void GetSystemTimeAsFileTime(FILETIME *ft);
BOOL SetFileTime(HANDLE h, const FILETIME *ct, const FILETIME *at, const FILETIME *wt);
BOOL CreateDirectoryA(const char *path, void *sec);
BOOL RemoveDirectoryA(const char *path);
BOOL DeleteFileA(const char *path);
BOOL MoveFileExA(const char *src, const char *dst, DWORD flags);
#ifdef __cplusplus
}
#endif
#endif
'''

IO_H = r'''#ifndef IWANT_FILE_WIN_STUB_IO_H
#define IWANT_FILE_WIN_STUB_IO_H
#include <cstdio>
#ifdef __cplusplus
extern "C" {
#endif
int _open_osfhandle(intptr_t osfhandle, int flags);
int _close(int fd);
int _commit(int fd);
int _fileno(FILE *f);
FILE *_fdopen(int fd, const char *mode);
#define _O_BINARY 0x8000
#define _O_WRONLY 1
#ifdef __cplusplus
}
#endif
#endif
'''


def make_shadow():
    shadow = "/tmp/iwant_file_win_incroot"
    if os.path.isdir(shadow):
        shutil.rmtree(shadow)
    os.makedirs(shadow)
    for name in os.listdir(SRC):
        if name == "debug":
            continue
        p = os.path.join(SRC, name)
        if os.path.isdir(p):
            os.symlink(p, os.path.join(shadow, name))
    return shadow


def main():
    cxx = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        print("file_win_syntax: no compiler")
        return 2
    shadow = make_shadow()
    ok = 0
    bad = 0
    with tempfile.TemporaryDirectory(prefix="iwant_file_win_") as d:
        with open(os.path.join(d, "windows.h"), "w", encoding="utf-8") as f:
            f.write(WIN_H)
        with open(os.path.join(d, "io.h"), "w", encoding="utf-8") as f:
            f.write(IO_H)
        for rel in ("src/file/fileTree.cpp", "src/file/file.cpp"):
            cmd = [cxx, "-std=gnu++11", "-fsyntax-only", "-Wall", "-Wextra", "-Werror",
                   "-Wno-unused-parameter", "-Wno-overloaded-virtual", "-Wno-unused-variable",
                   "-DWHERE_I=((void)0)", "-DWINDOWS_OS=1", "-DLINUX_OS=0", "-DFILE_TEST=0",
                   "-I", d, "-I", STUB, "-I", shadow, "-I", os.path.join(SRC, "file"),
                   os.path.join(ROOT, rel)]
            r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            if r.returncode == 0:
                ok += 1
            else:
                bad += 1
                print("FAIL  windows syntax %s" % rel)
                print(r.stdout[-3000:])
    print("FILE_WIN_SYNTAX pass=%d fail=%d" % (ok, bad))
    return 0 if bad == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
