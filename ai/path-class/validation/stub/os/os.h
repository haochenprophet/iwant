#ifndef OS_H
#define OS_H

// Minimal os.h for ai/path-class/validation.  The product os/os.h pulls in
// MySQL; the path package only needs the directory-name character types.
#if WINDOWS_OS
#include <windows.h>
#include <tchar.h>
typedef TCHAR DIR_T;
typedef TCHAR dir_t;
typedef TCHAR FILE_T;
typedef TCHAR file_t;
#endif

#if LINUX_OS
#include <dirent.h>
typedef char DIR_T;
typedef char dir_t;
typedef char FILE_T;
typedef char file_t;
#endif

#include "object/object.h"

#endif //OS_H
