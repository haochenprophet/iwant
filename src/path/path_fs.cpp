#include "path_fs.h"
#include "path_parse.h"
#include "path_match.h"

#include <string>
#include <vector>
#include <algorithm>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if WINDOWS_OS
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <limits.h>
#endif

#define CPATH_SEP ((WINDOWS_OS) ? '\\' : '/')

#ifndef PATH_FS_TEST
#define PATH_FS_TEST 0//1
#endif

namespace n_path {

	PathFlavor path_fs_flavor()
	{
#if WINDOWS_OS
		return PathFlavor::windows;
#else
		return PathFlavor::posix;
#endif
	}

#if WINDOWS_OS
	static std::wstring path_fs_widen(const std::string &s)
	{
		if (s.empty()) return std::wstring();
		{
			int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
			std::wstring w(n > 0 ? (size_t)n : 0, L'\0');

			if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
			return w;
		}
	}

	static std::string path_fs_narrow(const std::wstring &w)
	{
		if (w.empty()) return std::string();
		{
			int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
			std::string s(n > 0 ? (size_t)n : 0, '\0');

			if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
			return s;
		}
	}

	static bool path_fs_env_get(const std::string &name, std::string &value)
	{
		std::wstring wname = path_fs_widen(name);
		DWORD n = GetEnvironmentVariableW(wname.c_str(), nullptr, 0);
		std::vector<wchar_t> buf;

		if (n == 0) return false;
		buf.resize(n + 1);
		n = GetEnvironmentVariableW(wname.c_str(), &buf[0], (DWORD)buf.size());
		if (n == 0 || n >= buf.size()) return false;
		value = path_fs_narrow(std::wstring(&buf[0], n));
		return true;
	}
#else
	static bool path_fs_env_get(const std::string &name, std::string &value)
	{
		const char *v = getenv(name.c_str());

		if (v == nullptr) return false;
		value = v;
		return true;
	}
#endif

	static bool path_fs_is_absolute_any(const std::string &path)
	{
		return CpathParse::is_absolute(path, path_fs_flavor());
	}

	static std::string path_fs_absolute_lexical(const std::string &path)
	{
		PathFlavor f = path_fs_flavor();
		char sep = CpathParse::separator(f);
		std::string cwd;

		if (path.empty()) return std::string();
		if (path_fs_is_absolute_any(path)) return CpathParse::normalize(path, f);
		if (CpathFs::getcwd(cwd) != 0) return CpathParse::normalize(path, f);
		return CpathParse::normalize(cwd + sep + path, f);
	}

} // namespace n_path

CpathFs::CpathFs()
{
	this->name = "CpathFs";
	this->alias = "path_fs";
}

int CpathFs::my_init(void *p)
{
	this->name = "CpathFs";
	this->alias = "path_fs";
	return 0;
}

size_t CpathFs::my_size()
{
	return sizeof(CpathFs);
}

int CpathFs::getcwd(std::string &out)
{
#if WINDOWS_OS
	DWORD n = GetCurrentDirectoryW(0, nullptr);
	std::vector<wchar_t> buf;

	if (n == 0) return -1;
	buf.resize(n + 1);
	n = GetCurrentDirectoryW((DWORD)buf.size(), &buf[0]);
	if (n == 0) return -1;
	out = path_fs_narrow(std::wstring(&buf[0], n));
	return 0;
#else
	char buf[PATH_MAX];

	if (::getcwd(buf, sizeof(buf)) == nullptr) return -1;
	out = buf;
	return 0;
#endif
}

std::string CpathFs::home_dir()
{
	std::string value;

	if (path_fs_env_get("USERPROFILE", value) && !value.empty()) return value;
	if (path_fs_env_get("HOME", value) && !value.empty()) return value;
#if WINDOWS_OS
	{
		std::string drive;
		std::string path;

		if (path_fs_env_get("HOMEDRIVE", drive) && path_fs_env_get("HOMEPATH", path)) return drive + path;
	}
#endif
	return std::string();
}

std::string CpathFs::temp_dir()
{
#if WINDOWS_OS
	{
		DWORD n = GetTempPathW(0, nullptr);
		std::vector<wchar_t> buf;

		if (n == 0) return std::string();
		buf.resize(n + 1);
		n = GetTempPathW((DWORD)buf.size(), &buf[0]);
		if (n == 0) return std::string();
		return path_fs_narrow(std::wstring(&buf[0], n));
	}
#else
	{
		const char *tmp = getenv("TMPDIR");

		if (tmp != nullptr && tmp[0]) return tmp;
		return "/tmp";
	}
#endif
}

std::string CpathFs::expand_user(const std::string &path)
{
	std::string home;

	if (path.empty() || path[0] != '~') return path;
	if (path.size() > 1 && path[1] != '/' && path[1] != '\\') return path;
	home = home_dir();
	if (home.empty()) return path;
	if (path.size() == 1) return home;
	return home + path.substr(1);
}

std::string CpathFs::expand_env(const std::string &path)
{
	std::string out;
	size_t i = 0;

	while (i < path.size())
	{
		if (path[i] == '$')
		{
			size_t start;
			size_t end;
			std::string name;
			std::string value;

			if (i + 1 < path.size() && path[i + 1] == '{')
			{
				start = i + 2;
				end = path.find('}', start);
				if (end == std::string::npos) { out += path[i]; ++i; continue; }
				name = path.substr(start, end - start);
				i = end + 1;
			}
			else
			{
				start = i + 1;
				end = start;
				while (end < path.size() &&
					((path[end] >= 'A' && path[end] <= 'Z') || (path[end] >= 'a' && path[end] <= 'z') ||
						(path[end] >= '0' && path[end] <= '9') || path[end] == '_')) ++end;
				if (end == start) { out += path[i]; ++i; continue; }
				name = path.substr(start, end - start);
				i = end;
			}
			if (path_fs_env_get(name, value)) out += value;
			else
			{
				// keep the original spelling when the variable is undefined
				out += "$";
				if (path[start - 1] == '{') out += "{" + name + "}";
				else out += name;
			}
			continue;
		}
#if WINDOWS_OS
		if (path[i] == '%')
		{
			size_t end = path.find('%', i + 1);

			if (end != std::string::npos)
			{
				std::string name = path.substr(i + 1, end - i - 1);
				std::string value;

				if (!name.empty() && path_fs_env_get(name, value))
				{
					out += value;
					i = end + 1;
					continue;
				}
			}
		}
#endif
		out += path[i];
		++i;
	}
	return out;
}

std::string CpathFs::expand(const std::string &path)
{
	return CpathParse::normalize(expand_env(expand_user(path)), path_fs_flavor());
}

int CpathFs::absolute(const std::string &path, std::string &out, std::string *err)
{
	out.clear();
	if (err != nullptr) err->clear();
	if (path.empty())
	{
		if (err != nullptr) *err = "empty path";
		return -1;
	}
	out = path_fs_absolute_lexical(path);
	return out.empty() ? -1 : 0;
}

int CpathFs::canonical(const std::string &path, std::string &out, std::string *err)
{
	out.clear();
	if (err != nullptr) err->clear();
	if (path.empty())
	{
		if (err != nullptr) *err = "empty path";
		return -1;
	}
#if WINDOWS_OS
	{
		std::wstring wpath = path_fs_widen(path);
		DWORD attr = GetFileAttributesW(wpath.c_str());

		if (attr != INVALID_FILE_ATTRIBUTES)
		{
			HANDLE h = CreateFileW(wpath.c_str(), FILE_READ_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
				OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

			if (h != INVALID_HANDLE_VALUE)
			{
				DWORD n = GetFinalPathNameByHandleW(h, nullptr, 0, VOLUME_NAME_DOS);
				std::vector<wchar_t> buf;

				if (n > 0)
				{
					buf.resize(n + 1);
					n = GetFinalPathNameByHandleW(h, &buf[0], (DWORD)buf.size(), VOLUME_NAME_DOS);
					if (n > 0 && n < buf.size())
					{
						std::wstring full(&buf[0], n);

						if (full.compare(0, 4, L"\\\\?\\") == 0) full = full.substr(4);
						out = path_fs_narrow(full);
						CloseHandle(h);
						return 0;
					}
				}
				CloseHandle(h);
			}
		}
		{
			DWORD n = GetFullPathNameW(wpath.c_str(), 0, nullptr, nullptr);
			std::vector<wchar_t> buf;

			if (n == 0) { if (err != nullptr) *err = "GetFullPathName failed"; return -1; }
			buf.resize(n + 1);
			n = GetFullPathNameW(wpath.c_str(), (DWORD)buf.size(), &buf[0], nullptr);
			if (n == 0 || n >= buf.size()) { if (err != nullptr) *err = "GetFullPathName failed"; return -1; }
			out = path_fs_narrow(std::wstring(&buf[0], n));
		}
		return 0;
	}
#else
	{
		char buf[PATH_MAX];

		if (realpath(path.c_str(), buf) != nullptr)
		{
			out = buf;
			return 0;
		}
	}
	out = path_fs_absolute_lexical(path);
	return out.empty() ? -1 : 0;
#endif
}

bool CpathFs::exists(const std::string &path)
{
#if WINDOWS_OS
	std::wstring w = path_fs_widen(path);
	return GetFileAttributesW(w.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
	struct stat st;
	return stat(path.c_str(), &st) == 0;
#endif
}

bool CpathFs::is_file(const std::string &path)
{
#if WINDOWS_OS
	std::wstring w = path_fs_widen(path);
	DWORD attr = GetFileAttributesW(w.c_str());

	if (attr == INVALID_FILE_ATTRIBUTES) return false;
	return (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
#else
	struct stat st;
	if (stat(path.c_str(), &st) != 0) return false;
	return S_ISREG(st.st_mode);
#endif
}

bool CpathFs::is_dir(const std::string &path)
{
#if WINDOWS_OS
	std::wstring w = path_fs_widen(path);
	DWORD attr = GetFileAttributesW(w.c_str());

	if (attr == INVALID_FILE_ATTRIBUTES) return false;
	return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
	struct stat st;
	if (stat(path.c_str(), &st) != 0) return false;
	return S_ISDIR(st.st_mode);
#endif
}

bool CpathFs::is_within(const std::string &child, const std::string &parent)
{
	PathFlavor f = path_fs_flavor();
	std::string c;
	std::string p;
	char sep = CpathParse::separator(f);

	if (child.empty() || parent.empty()) return false;
	if (canonical(child, c) != 0) c = path_fs_absolute_lexical(child);
	if (canonical(parent, p) != 0) p = path_fs_absolute_lexical(parent);
	if (c.empty() || p.empty()) return false;
	if (f == PathFlavor::windows) { c = CpathParse::win_normcase(c); p = CpathParse::win_normcase(p); }
	if (c == p) return true;
	if (p.size() > 1 && (p[p.size() - 1] == sep)) return c.compare(0, p.size(), p) == 0;
	return c.size() > p.size() && c.compare(0, p.size(), p) == 0 && c[p.size()] == sep;
}

bool CpathFs::is_same(const std::string &a, const std::string &b)
{
	PathFlavor f = path_fs_flavor();
	std::string ca;
	std::string cb;

	if (canonical(a, ca) != 0) ca = path_fs_absolute_lexical(a);
	if (canonical(b, cb) != 0) cb = path_fs_absolute_lexical(b);
	if (ca.empty() || cb.empty()) return false;
	if (f == PathFlavor::windows) return CpathParse::win_normcase(ca) == CpathParse::win_normcase(cb);
	return ca == cb;
}


#if WINDOWS_OS
	static long long path_fs_filetime_unix(const FILETIME &ft)
	{
		ULARGE_INTEGER u;

		u.LowPart = ft.dwLowDateTime;
		u.HighPart = ft.dwHighDateTime;
		//signed subtraction: FILETIME values before 1970 must yield negative unix seconds
		return ((long long)u.QuadPart - 116444736000000000LL) / 10000000LL;
	}
#endif

int CpathFs::info(const std::string &path, CpathInfo &out, std::string *err)
{
	out = CpathInfo();
	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(path);
		DWORD attr = GetFileAttributesW(w.c_str());
		HANDLE h;
		BY_HANDLE_FILE_INFORMATION fi;

		if (attr == INVALID_FILE_ATTRIBUTES) { if (err != nullptr) *err = "path not found"; return -1; }
		out.exists = true;
		out.attributes = attr;
		out.is_dir = (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
		out.is_link = (attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
		out.readonly = (attr & FILE_ATTRIBUTE_READONLY) != 0;
		out.hidden = (attr & FILE_ATTRIBUTE_HIDDEN) != 0;
		out.system = (attr & FILE_ATTRIBUTE_SYSTEM) != 0;
		h = CreateFileW(w.c_str(), FILE_READ_ATTRIBUTES,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
			OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
		if (h == INVALID_HANDLE_VALUE) { if (err != nullptr) *err = "cannot open attributes"; return -1; }
		ZeroMemory(&fi, sizeof(fi));
		if (GetFileInformationByHandle(h, &fi))
		{
			out.size = ((long long)fi.nFileSizeHigh << 32) | (long long)fi.nFileSizeLow;
			out.mtime = path_fs_filetime_unix(fi.ftLastWriteTime);
			out.atime = path_fs_filetime_unix(fi.ftLastAccessTime);
			out.ctime = path_fs_filetime_unix(fi.ftCreationTime);
		}
		CloseHandle(h);
		out.is_file = !out.is_dir;
		return 0;
	}
#else
	{
		struct stat st;

		if (lstat(path.c_str(), &st) != 0) { if (err != nullptr) *err = "path not found"; return -1; }
		out.exists = true;
		out.is_link = S_ISLNK(st.st_mode);
		out.is_file = S_ISREG(st.st_mode);
		out.is_dir = S_ISDIR(st.st_mode);
		out.attributes = (unsigned long long)st.st_mode;
		out.size = (long long)st.st_size;
		out.mtime = (long long)st.st_mtime;
		out.atime = (long long)st.st_atime;
		out.ctime = (long long)st.st_ctime;
		return 0;
	}
#endif
}

std::string CpathFs::type_name(const CpathInfo &info)
{
	if (!info.exists) return "missing";
	if (info.is_link) return "link";
	if (info.is_dir) return "dir";
	if (info.is_file) return "file";
	return "other";
}

bool CpathFs::is_link(const std::string &path)
{
	CpathInfo st;

	if (CpathFs::info(path, st) != 0) return false;
	return st.is_link;
}

int CpathFs::readlink(const std::string &path, std::string &out, std::string *err)
{
	CpathInfo info;

	out.clear();
	if (err != nullptr) err->clear();
	if (CpathFs::info(path, info, err) != 0) return -1;
	if (!info.is_link) { if (err != nullptr) *err = "not a link"; return -1; }
#if WINDOWS_OS
	// Final path of a normally opened handle follows the reparse point.
	return canonical(path, out, err);
#else
	{
		char buf[4096];
		ssize_t n = ::readlink(path.c_str(), buf, sizeof(buf) - 1);

		if (n < 0) { if (err != nullptr) *err = "readlink failed"; return -1; }
		out.assign(buf, (size_t)n);
		return 0;
	}
#endif
}

std::string CpathFs::volume_root(const std::string &path)
{
#if WINDOWS_OS
	{
		std::string abs;
		CpathParts parts;

		if (path.empty()) return std::string();
		if (CpathFs::absolute(path, abs, nullptr) != 0) return std::string();
		if (!CpathParse::split(abs, parts, PathFlavor::windows)) return std::string();
		if (parts.unc) return "\\\\" + parts.unc_server + "\\" + parts.unc_share + "\\";
		if (parts.has_drive) return parts.drive + "\\";
		return std::string();
	}
#else
	(void)path;
	return "/";
#endif
}

unsigned long long CpathFs::disk_free(const std::string &path)
{
#if WINDOWS_OS
	{
		ULARGE_INTEGER free_bytes;
		ULARGE_INTEGER total_bytes;
		ULARGE_INTEGER total_free;
		std::string root = volume_root(path);

		if (root.empty()) return 0;
		{
			std::wstring w = path_fs_widen(root);

			if (!GetDiskFreeSpaceExW(w.c_str(), &free_bytes, &total_bytes, &total_free)) return 0;
		}
		return (unsigned long long)free_bytes.QuadPart;
	}
#else
	{
		struct statvfs vfs;

		(void)path;
		if (statvfs("/", &vfs) != 0) return 0;
		return (unsigned long long)vfs.f_bavail * (unsigned long long)vfs.f_frsize;
	}
#endif
}


#if WINDOWS_OS
	static bool path_fs_exists_w(const std::wstring &w, DWORD *attr = nullptr)
	{
		DWORD a = GetFileAttributesW(w.c_str());

		if (attr != nullptr) *attr = a;
		return a != INVALID_FILE_ATTRIBUTES;
	}
#endif


int CpathFs::validate_path(const std::string &path, std::string *err)
{
	PathFlavor f = path_fs_flavor();
	char sep = CpathParse::separator(f);
	size_t begin = 0;

	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
	if (path.size() > 4096) { if (err != nullptr) *err = "path too long (limit 4096)"; return -1; }
	while (begin <= path.size())
	{
		size_t end = path.find(sep, begin);
		size_t len = (end == std::string::npos ? path.size() : end) - begin;

		if (len > 255) { if (err != nullptr) *err = "path component too long (limit 255)"; return -1; }
		if (end == std::string::npos) break;
		begin = end + 1;
	}
	return 0;
}

int CpathFs::make_dir(const std::string &path, bool recursive, bool ok_if_exists, std::string *err)
{
	if (validate_path(path, err) != 0) return -1;
	std::string abs;
	CpathParts parts;

	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
	if (absolute(path, abs, nullptr) != 0) { if (err != nullptr) *err = "cannot absolutize path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(abs);
		DWORD attr = 0;

		if (path_fs_exists_w(w, &attr))
		{
			if (attr & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (ok_if_exists) return 0;
				if (err != nullptr) *err = "already exists";
				return -1;
			}
			if (err != nullptr) *err = "exists and is not a directory";
			return -1;
		}
		if (!recursive)
		{
			std::string parent = CpathParse::dirname(abs, PathFlavor::windows);
			std::wstring wp = path_fs_widen(parent);

			if (!parent.empty() && parent != "." && !path_fs_exists_w(wp))
			{
				if (err != nullptr) *err = "parent directory missing";
				return -1;
			}
			if (!CreateDirectoryW(w.c_str(), nullptr)) { if (err != nullptr) *err = "CreateDirectory failed"; return -1; }
			return 0;
		}
		if (CpathParse::split(abs, parts, PathFlavor::windows) == false) { if (err != nullptr) *err = "split failed"; return -1; }
		{
			std::string acc = parts.root;

			for (size_t i = 0; i < parts.comps.size(); ++i)
			{
				if (!acc.empty() && acc[acc.size() - 1] != '\\') acc.push_back('\\');
				acc += parts.comps[i];
				{
					std::wstring wa = path_fs_widen(acc);

					if (!path_fs_exists_w(wa))
					{
						if (!CreateDirectoryW(wa.c_str(), nullptr)) { if (err != nullptr) *err = "CreateDirectory failed"; return -1; }
					}
				}
			}
		}
		return 0;
	}
#else
	{
		bool exists = false;
		struct stat st;

		if (lstat(abs.c_str(), &st) == 0)
		{
			exists = true;
			if (!S_ISDIR(st.st_mode)) { if (err != nullptr) *err = "exists and is not a directory"; return -1; }
			if (ok_if_exists) return 0;
			if (err != nullptr) *err = "already exists";
			return -1;
		}
		(void)exists;
		if (recursive)
		{
			std::string acc;

			if (CpathParse::split(abs, parts, PathFlavor::posix) == false) { if (err != nullptr) *err = "split failed"; return -1; }
			acc = parts.root;
			for (size_t i = 0; i < parts.comps.size(); ++i)
			{
				acc += parts.comps[i];
				mkdir(acc.c_str(), 0777);
				acc.push_back('/');
			}
			return 0;
		}
		if (mkdir(abs.c_str(), 0777) != 0) { if (err != nullptr) *err = "mkdir failed"; return -1; }
		return 0;
	}
#endif
}

int CpathFs::touch(const std::string &path, std::string *err)
{
	if (validate_path(path, err) != 0) return -1;
	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(path);
		HANDLE h = CreateFileW(w.c_str(), GENERIC_WRITE,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
			OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

		if (h == INVALID_HANDLE_VALUE) { if (err != nullptr) *err = "cannot open file for touch"; return -1; }
		{
			FILETIME now;
			SYSTEMTIME st;

			GetSystemTime(&st);
			SystemTimeToFileTime(&st, &now);
			SetFileTime(h, nullptr, &now, &now);
		}
		CloseHandle(h);
		return 0;
	}
#else
	{
		int fd = open(path.c_str(), O_WRONLY | O_CREAT, 0644);

		if (fd < 0) { if (err != nullptr) *err = "cannot open file for touch"; return -1; }
		close(fd);
		utimensat(AT_FDCWD, path.c_str(), nullptr, 0);
		return 0;
	}
#endif
}

int CpathFs::create_empty(const std::string &path, std::string *err)
{
	if (validate_path(path, err) != 0) return -1;
	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(path);
		HANDLE h = CreateFileW(w.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
			CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);

		if (h == INVALID_HANDLE_VALUE)
		{
			if (err != nullptr) *err = (GetLastError() == ERROR_FILE_EXISTS || GetLastError() == ERROR_ALREADY_EXISTS)
				? "already exists" : "create failed";
			return -1;
		}
		CloseHandle(h);
		return 0;
	}
#else
	{
		int fd = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);

		if (fd < 0) { if (err != nullptr) *err = (errno == EEXIST) ? "already exists" : "create failed"; return -1; }
		close(fd);
		return 0;
	}
#endif
}

int CpathFs::temp_path(const std::string &dir, const std::string &prefix, std::string &out, std::string *err)
{
	std::string base = dir;
	std::string p = prefix.empty() ? std::string("path") : prefix;
	unsigned long long seed;

	if (err != nullptr) err->clear();
	if (base.empty()) base = temp_dir();
	if (base.empty()) { if (err != nullptr) *err = "no temp directory"; return -1; }
#if WINDOWS_OS
	seed = ((unsigned long long)GetCurrentProcessId() << 32) ^ (unsigned long long)GetTickCount64();
#else
	seed = (unsigned long long)getpid();
#endif
	for (int i = 0; i < 10000; ++i)
	{
		char tail[64];
		std::string candidate;

		snprintf(tail, sizeof(tail), "_%llx_%d.tmp", seed, i);
		candidate = base;
		if (candidate[candidate.size() - 1] != '/' && candidate[candidate.size() - 1] != '\\') candidate.push_back(CPATH_SEP);
		candidate += p + tail;
		if (!exists(candidate)) { out = candidate; return 0; }
	}
	if (err != nullptr) *err = "cannot find a free temp name";
	return -1;
}


#if WINDOWS_OS
	static int path_fs_rmtree_win(const std::wstring &dir, int depth, std::string *err)
	{
		std::wstring pattern = dir + L"\\*";
		WIN32_FIND_DATAW ffd;
		HANDLE hFind;

		if (depth > 128) { if (err != nullptr) *err = "directory depth exceeds 128"; return -1; }
		hFind = FindFirstFileW(pattern.c_str(), &ffd);
		if (hFind == INVALID_HANDLE_VALUE) { if (err != nullptr) *err = "cannot enumerate directory"; return -1; }
		do
		{
			std::wstring entry;

			if (wcscmp(ffd.cFileName, L".") == 0 || wcscmp(ffd.cFileName, L"..") == 0) continue;
			entry = dir + L"\\" + ffd.cFileName;
			if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (ffd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
				{
					// Remove the junction/symlink itself, never recurse into its target.
					if (!RemoveDirectoryW(entry.c_str())) { if (err != nullptr) *err = "remove reparse point failed"; FindClose(hFind); return -1; }
					continue;
				}
				// the recursive call already removes the child directory itself
				if (path_fs_rmtree_win(entry, depth + 1, err) != 0) { FindClose(hFind); return -1; }
				continue;
			}
			if (ffd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(entry.c_str(), FILE_ATTRIBUTE_NORMAL);
			if (!DeleteFileW(entry.c_str())) { if (err != nullptr) *err = "delete file failed"; FindClose(hFind); return -1; }
		} while (FindNextFileW(hFind, &ffd) != 0);
		FindClose(hFind);
		if (!RemoveDirectoryW(dir.c_str())) { if (err != nullptr) *err = "remove directory failed"; return -1; }
		return 0;
	}
#else
	static int path_fs_rmtree_posix(const std::string &dir, int depth, std::string *err)
	{
		DIR *d;
		struct dirent *entry;
		struct stat st;

		if (depth > 128) { if (err != nullptr) *err = "directory depth exceeds 128"; return -1; }
		if ((d = opendir(dir.c_str())) == nullptr) { if (err != nullptr) *err = "cannot enumerate directory"; return -1; }
		while ((entry = readdir(d)) != nullptr)
		{
			std::string child;

			if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
			child = dir + "/" + entry->d_name;
			if (lstat(child.c_str(), &st) != 0) { closedir(d); if (err != nullptr) *err = "lstat failed"; return -1; }
			if (S_ISDIR(st.st_mode) && !S_ISLNK(st.st_mode))
			{
				// the recursive call already removes the child directory itself
				if (path_fs_rmtree_posix(child, depth + 1, err) != 0) { closedir(d); return -1; }
			}
			else
			{
				if (unlink(child.c_str()) != 0) { closedir(d); if (err != nullptr) *err = "delete file failed"; return -1; }
			}
		}
		closedir(d);
		if (rmdir(dir.c_str()) != 0) { if (err != nullptr) *err = "remove directory failed"; return -1; }
		return 0;
	}
#endif

static bool path_fs_refuse_root(const std::string &abs, std::string *err)
{
	CpathParts parts;
	std::string normalized = CpathParse::normalize(abs, path_fs_flavor());

	if (normalized == "." || normalized == ".." || normalized.empty())
	{
		if (err != nullptr) *err = "refuse to remove current/relative root";
		return true;
	}
	if (!CpathParse::split(abs, parts, path_fs_flavor())) return true;
	if (parts.absolute && parts.comps.empty())
	{
		// C:\, \\server\share\, "/", "//"
		if (err != nullptr) *err = "refuse to remove a filesystem root";
		return true;
	}
	return false;
}

int CpathFs::remove_file(const std::string &path, std::string *err)
{
	if (validate_path(path, err) != 0) return -1;
	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(path);
		DWORD attr = GetFileAttributesW(w.c_str());

		if (attr == INVALID_FILE_ATTRIBUTES) { if (err != nullptr) *err = "not found"; return -1; }
		if (attr & FILE_ATTRIBUTE_DIRECTORY) { if (err != nullptr) *err = "is a directory"; return -1; }
		if (attr & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(w.c_str(), FILE_ATTRIBUTE_NORMAL);
		if (!DeleteFileW(w.c_str())) { if (err != nullptr) *err = "delete file failed"; return -1; }
		return 0;
	}
#else
	{
		struct stat st;

		if (lstat(path.c_str(), &st) != 0) { if (err != nullptr) *err = "not found"; return -1; }
		if (S_ISDIR(st.st_mode)) { if (err != nullptr) *err = "is a directory"; return -1; }
		if (unlink(path.c_str()) != 0) { if (err != nullptr) *err = "delete file failed"; return -1; }
		return 0;
	}
#endif
}

int CpathFs::remove_dir(const std::string &path, std::string *err)
{
	if (validate_path(path, err) != 0) return -1;
	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(path);
		DWORD attr = GetFileAttributesW(w.c_str());

		if (attr == INVALID_FILE_ATTRIBUTES) { if (err != nullptr) *err = "not found"; return -1; }
		if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) { if (err != nullptr) *err = "not a directory"; return -1; }
		if (!RemoveDirectoryW(w.c_str()))
		{
			if (err != nullptr) *err = (GetLastError() == ERROR_DIR_NOT_EMPTY) ? "directory not empty" : "remove directory failed";
			return -1;
		}
		return 0;
	}
#else
	{
		struct stat st;

		if (lstat(path.c_str(), &st) != 0) { if (err != nullptr) *err = "not found"; return -1; }
		if (!S_ISDIR(st.st_mode)) { if (err != nullptr) *err = "not a directory"; return -1; }
		if (rmdir(path.c_str()) != 0) { if (err != nullptr) *err = (errno == ENOTEMPTY) ? "directory not empty" : "remove directory failed"; return -1; }
		return 0;
	}
#endif
}

int CpathFs::remove_tree(const std::string &path, std::string *err)
{
	if (validate_path(path, err) != 0) return -1;
	std::string abs;

	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
	if (path == "." || path == "..") { if (err != nullptr) *err = "refuse to remove current/relative root"; return -1; }
	if (absolute(path, abs, nullptr) != 0) { if (err != nullptr) *err = "cannot absolutize path"; return -1; }
	if (path_fs_refuse_root(abs, err)) return -1;
	{
		std::string cwd;

		if (getcwd(cwd) == 0 &&
			CpathParse::win_normcase(CpathParse::normalize(cwd, path_fs_flavor())) ==
			CpathParse::win_normcase(CpathParse::normalize(abs, path_fs_flavor())))
		{
			if (err != nullptr) *err = "refuse to remove the working directory";
			return -1;
		}
	}
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(abs);
		DWORD attr = GetFileAttributesW(w.c_str());

		if (attr == INVALID_FILE_ATTRIBUTES) { if (err != nullptr) *err = "not found"; return -1; }
		if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) { if (err != nullptr) *err = "not a directory"; return -1; }
		if (attr & FILE_ATTRIBUTE_REPARSE_POINT)
		{
			if (!RemoveDirectoryW(w.c_str())) { if (err != nullptr) *err = "remove reparse point failed"; return -1; }
			return 0;
		}
		return path_fs_rmtree_win(w, 0, err);
	}
#else
	{
		struct stat st;

		if (lstat(abs.c_str(), &st) != 0) { if (err != nullptr) *err = "not found"; return -1; }
		if (!S_ISDIR(st.st_mode) || S_ISLNK(st.st_mode)) { if (err != nullptr) *err = "not a directory"; return -1; }
		return path_fs_rmtree_posix(abs, 0, err);
	}
#endif
}


#if WINDOWS_OS
	static FILETIME path_fs_unix_filetime(long long unix_seconds)
	{
		ULARGE_INTEGER u;
		FILETIME ft;

		u.QuadPart = (unsigned long long)unix_seconds * 10000000ULL + 116444736000000000ULL;
		ft.dwLowDateTime = u.LowPart;
		ft.dwHighDateTime = u.HighPart;
		return ft;
	}
#endif

int CpathFs::rename_path(const std::string &from, const std::string &to, bool overwrite, std::string *err)
{
	if (validate_path(from, err) != 0 || validate_path(to, err) != 0) return -1;
	if (err != nullptr) err->clear();
	if (from.empty() || to.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring wf = path_fs_widen(from);
		std::wstring wt = path_fs_widen(to);
		DWORD sattr = GetFileAttributesW(wf.c_str());
		DWORD tattr = GetFileAttributesW(wt.c_str());
		DWORD flags = overwrite ? MOVEFILE_REPLACE_EXISTING : 0;

		if (sattr == INVALID_FILE_ATTRIBUTES) { if (err != nullptr) *err = "not found"; return -1; }
		if (tattr != INVALID_FILE_ATTRIBUTES && !overwrite) { if (err != nullptr) *err = "already exists"; return -1; }
		if (!MoveFileExW(wf.c_str(), wt.c_str(), flags))
		{
			DWORD code = GetLastError();

			if (err != nullptr) *err = (code == ERROR_NOT_SAME_DEVICE) ? "cross-volume rename not supported" : "rename failed";
			return -1;
		}
		return 0;
	}
#else
	{
		struct stat st;

		if (lstat(from.c_str(), &st) != 0) { if (err != nullptr) *err = "not found"; return -1; }
		if (!overwrite && lstat(to.c_str(), &st) == 0) { if (err != nullptr) *err = "already exists"; return -1; }
		if (rename(from.c_str(), to.c_str()) != 0)
		{
			if (err != nullptr) *err = (errno == EXDEV) ? "cross-volume rename not supported" : "rename failed";
			return -1;
		}
		return 0;
	}
#endif
}

int CpathFs::set_attribute(const std::string &path, int kind, bool value, std::string *err)
{
	if (validate_path(path, err) != 0) return -1;
	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(path);
		DWORD attr = GetFileAttributesW(w.c_str());
		DWORD mask;

		if (attr == INVALID_FILE_ATTRIBUTES) { if (err != nullptr) *err = "not found"; return -1; }
		if (kind == 0) mask = FILE_ATTRIBUTE_READONLY;
		else mask = FILE_ATTRIBUTE_HIDDEN;
		if (value) attr |= mask;
		else attr &= ~mask;
		if (!SetFileAttributesW(w.c_str(), attr)) { if (err != nullptr) *err = "set attribute failed"; return -1; }
		return 0;
	}
#else
	{
		struct stat st;

		if (lstat(path.c_str(), &st) != 0) { if (err != nullptr) *err = "not found"; return -1; }
		if (kind == 1) { if (err != nullptr) *err = "hidden attribute is not supported on posix"; return -1; }
		{
			mode_t mode = st.st_mode;

			if (value) mode &= (mode_t) ~(S_IWUSR | S_IWGRP | S_IWOTH);
			else mode |= S_IWUSR;
			if (chmod(path.c_str(), mode) != 0) { if (err != nullptr) *err = "chmod failed"; return -1; }
		}
		return 0;
	}
#endif
}

int CpathFs::set_times(const std::string &path, long long mtime, long long atime, std::string *err)
{
	if (validate_path(path, err) != 0) return -1;
	if (err != nullptr) err->clear();
	if (path.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
	if (mtime < 0 || mtime > 253402300799LL) { if (err != nullptr) *err = "invalid mtime"; return -1; }
	if (atime < 0) atime = mtime;
	if (atime > 253402300799LL) { if (err != nullptr) *err = "invalid atime"; return -1; }
#if WINDOWS_OS
	{
		std::wstring w = path_fs_widen(path);
		HANDLE h = CreateFileW(w.c_str(), FILE_WRITE_ATTRIBUTES,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
			OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

		if (h == INVALID_HANDLE_VALUE) { if (err != nullptr) *err = "not found"; return -1; }
		{
			FILETIME mt = path_fs_unix_filetime(mtime);
			FILETIME at = path_fs_unix_filetime(atime);

			if (!SetFileTime(h, nullptr, &at, &mt)) { CloseHandle(h); if (err != nullptr) *err = "set times failed"; return -1; }
		}
		CloseHandle(h);
		return 0;
	}
#else
	{
		struct timespec ts[2];

		ts[0].tv_sec = (time_t)atime;
		ts[0].tv_nsec = 0;
		ts[1].tv_sec = (time_t)mtime;
		ts[1].tv_nsec = 0;
		if (utimensat(AT_FDCWD, path.c_str(), ts, 0) != 0) { if (err != nullptr) *err = "set times failed"; return -1; }
		return 0;
	}
#endif
}

int CpathFs::create_symlink(const std::string &target, const std::string &link, std::string *err)
{
	if (validate_path(target, err) != 0 || validate_path(link, err) != 0) return -1;
	if (err != nullptr) err->clear();
	if (target.empty() || link.empty()) { if (err != nullptr) *err = "empty path"; return -1; }
#if WINDOWS_OS
	{
		std::wstring wt = path_fs_widen(target);
		std::wstring wl = path_fs_widen(link);
		DWORD tattr = GetFileAttributesW(wt.c_str());
		DWORD flags = 0x2; // SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE

		if (tattr != INVALID_FILE_ATTRIBUTES && (tattr & FILE_ATTRIBUTE_DIRECTORY)) flags |= 1; // directory
		if (!CreateSymbolicLinkW(wl.c_str(), wt.c_str(), flags))
		{
			DWORD code = GetLastError();

			if (err != nullptr) *err = (code == 1314) ? "symlink requires developer mode/privilege" : "symlink failed";
			return -1;
		}
		return 0;
	}
#else
	if (symlink(target.c_str(), link.c_str()) != 0) { if (err != nullptr) *err = "symlink failed"; return -1; }
	return 0;
#endif
}


#if WINDOWS_OS
	static int path_fs_find_dir(const std::wstring &dir, const std::string &rel,
		const std::string &pattern, bool ci, std::vector<std::string> &out, int depth, std::string *err)
	{
		std::wstring search = dir + L"\\*";
		WIN32_FIND_DATAW ffd;
		HANDLE hFind;
		std::vector<std::pair<std::wstring, DWORD> > entries;

		if (depth > 128) { if (err != nullptr) *err = "directory depth exceeds 128"; return -1; }
		hFind = FindFirstFileW(search.c_str(), &ffd);
		if (hFind == INVALID_HANDLE_VALUE) { if (err != nullptr) *err = "cannot enumerate directory"; return -1; }
		do
		{
			if (wcscmp(ffd.cFileName, L".") == 0 || wcscmp(ffd.cFileName, L"..") == 0) continue;
			entries.push_back(std::make_pair(std::wstring(ffd.cFileName), ffd.dwFileAttributes));
		} while (FindNextFileW(hFind, &ffd) != 0);
		FindClose(hFind);
		std::sort(entries.begin(), entries.end());
		{
			size_t i;

			for (i = 0; i < entries.size(); ++i)
			{
				std::wstring wname = entries[i].first;
				std::wstring wchild = dir + L"\\" + wname;
				std::string name = path_fs_narrow(wname);
				std::string child = path_fs_narrow(wchild);
				std::string relname = rel.empty() ? name : rel + "/" + name;

				if (entries[i].second & FILE_ATTRIBUTE_DIRECTORY)
				{
					if (entries[i].second & FILE_ATTRIBUTE_REPARSE_POINT) continue;
					if (path_fs_find_dir(wchild, relname, pattern, ci, out, depth + 1, err) != 0) return -1;
					continue;
				}
				if (pattern.find('/') != std::string::npos || pattern.find('\\') != std::string::npos)
				{
					if (CpathMatch::match_path(pattern, relname, true, ci)) out.push_back(child);
				}
				else if (CpathMatch::match(pattern, name, ci)) out.push_back(child);
			}
		}
		return 0;
	}

	static int path_fs_tree_dir(const std::wstring &dir, const std::wstring &indent, int depth,
		int max_depth, std::vector<std::string> &out, std::string *err)
	{
		std::wstring search = dir + L"\\*";
		WIN32_FIND_DATAW ffd;
		HANDLE hFind;
		std::vector<std::pair<std::wstring, DWORD> > entries;

		if (depth > 128) return 0;
		hFind = FindFirstFileW(search.c_str(), &ffd);
		if (hFind == INVALID_HANDLE_VALUE) { if (err != nullptr) *err = "cannot enumerate directory"; return -1; }
		do
		{
			if (wcscmp(ffd.cFileName, L".") == 0 || wcscmp(ffd.cFileName, L"..") == 0) continue;
			entries.push_back(std::make_pair(std::wstring(ffd.cFileName), ffd.dwFileAttributes));
		} while (FindNextFileW(hFind, &ffd) != 0);
		FindClose(hFind);
		std::sort(entries.begin(), entries.end());
		{
			size_t i;

			for (i = 0; i < entries.size(); ++i)
			{
				bool is_dir = (entries[i].second & FILE_ATTRIBUTE_DIRECTORY) != 0;
				bool is_link = (entries[i].second & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
				std::wstring line = indent + entries[i].first + (is_dir ? L"/" : L"");

				out.push_back(path_fs_narrow(line));
				if (is_dir && !is_link && depth < max_depth)
				{
					std::wstring child = dir + L"\\" + entries[i].first;

					if (path_fs_tree_dir(child, indent + L"  ", depth + 1, max_depth, out, err) != 0) return -1;
				}
			}
		}
		return 0;
	}

	static bool path_fs_du_dir(const std::wstring &dir, unsigned long long &bytes,
		unsigned long long &files, std::string *err)
	{
		std::wstring search = dir + L"\\*";
		WIN32_FIND_DATAW ffd;
		HANDLE hFind = FindFirstFileW(search.c_str(), &ffd);

		if (hFind == INVALID_HANDLE_VALUE) { if (err != nullptr) *err = "cannot enumerate directory"; return false; }
		do
		{
			std::wstring child;

			if (wcscmp(ffd.cFileName, L".") == 0 || wcscmp(ffd.cFileName, L"..") == 0) continue;
			child = dir + L"\\" + ffd.cFileName;
			if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			{
				if (ffd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
				if (!path_fs_du_dir(child, bytes, files, err)) { FindClose(hFind); return false; }
				continue;
			}
			bytes += ((unsigned long long)ffd.nFileSizeHigh << 32) | ffd.nFileSizeLow;
			files++;
		} while (FindNextFileW(hFind, &ffd) != 0);
		FindClose(hFind);
		return true;
	}

	static int path_fs_list_detail_dir(const std::wstring &dir, std::vector<std::string> &out, std::string *err)
	{
		std::wstring search = dir + L"\\*";
		WIN32_FIND_DATAW ffd;
		HANDLE hFind;
		std::vector<std::pair<std::wstring, DWORD> > entries;

		hFind = FindFirstFileW(search.c_str(), &ffd);
		if (hFind == INVALID_HANDLE_VALUE) { if (err != nullptr) *err = "cannot enumerate directory"; return -1; }
		do
		{
			if (wcscmp(ffd.cFileName, L".") == 0 || wcscmp(ffd.cFileName, L"..") == 0) continue;
			entries.push_back(std::make_pair(std::wstring(ffd.cFileName), ffd.dwFileAttributes));
		} while (FindNextFileW(hFind, &ffd) != 0);
		FindClose(hFind);
		std::sort(entries.begin(), entries.end());
		{
			size_t i;

			for (i = 0; i < entries.size(); ++i)
			{
				DWORD attr = entries[i].second;
				const char *type = (attr & FILE_ATTRIBUTE_REPARSE_POINT) ? "link" :
					((attr & FILE_ATTRIBUTE_DIRECTORY) ? "dir" : "file");
				char line[128];
				unsigned long long size = 0;

				if (!(attr & FILE_ATTRIBUTE_DIRECTORY))
				{
					// size is filled in by the caller-facing loop below (needs WIN32_FIND_DATAW),
					// so re-query through info() to keep the value exact.
					CpathInfo st;
					std::string name = path_fs_narrow(entries[i].first);

					if (CpathFs::info(path_fs_narrow(dir + L"\\" + entries[i].first), st, nullptr) == 0) size = (unsigned long long)st.size;
					snprintf(line, sizeof(line), "%s %llu ", type, size);
					out.push_back(std::string(line) + name);
					continue;
				}
				snprintf(line, sizeof(line), "%s 0 ", type);
				out.push_back(std::string(line) + path_fs_narrow(entries[i].first));
			}
		}
		return 0;
	}
#endif

int CpathFs::find(const std::string &root_dir, const std::string &pattern,
	bool case_insensitive, std::vector<std::string> &out, std::string *err)
{
	out.clear();
	if (err != nullptr) err->clear();
	if (root_dir.empty() || pattern.empty()) { if (err != nullptr) *err = "empty argument"; return -1; }
	if (!is_dir(root_dir)) { if (err != nullptr) *err = "not a directory"; return -1; }
#if WINDOWS_OS
	if (path_fs_find_dir(path_fs_widen(root_dir), "", pattern, case_insensitive, out, 0, err) != 0) return -1;
	std::sort(out.begin(), out.end());
	return 0;
#else
	(void)err;
	return -1;
#endif
}

int CpathFs::tree(const std::string &root_dir, int max_depth, std::vector<std::string> &out, std::string *err)
{
	out.clear();
	if (err != nullptr) err->clear();
	if (root_dir.empty()) { if (err != nullptr) *err = "empty argument"; return -1; }
	if (!is_dir(root_dir)) { if (err != nullptr) *err = "not a directory"; return -1; }
	if (max_depth <= 0) max_depth = 128;
#if WINDOWS_OS
	return path_fs_tree_dir(path_fs_widen(root_dir), L"", 1, max_depth, out, err);
#else
	(void)out;
	return -1;
#endif
}

int CpathFs::du(const std::string &root_dir, unsigned long long &bytes, unsigned long long &files, std::string *err)
{
	bytes = 0;
	files = 0;
	if (err != nullptr) err->clear();
	if (root_dir.empty()) { if (err != nullptr) *err = "empty argument"; return -1; }
	if (!is_dir(root_dir)) { if (err != nullptr) *err = "not a directory"; return -1; }
#if WINDOWS_OS
	if (!path_fs_du_dir(path_fs_widen(root_dir), bytes, files, err)) return -1;
	return 0;
#else
	return -1;
#endif
}

int CpathFs::list_detail(const std::string &dir, std::vector<std::string> &out, std::string *err)
{
	out.clear();
	if (err != nullptr) err->clear();
	if (dir.empty()) { if (err != nullptr) *err = "empty argument"; return -1; }
	if (!is_dir(dir)) { if (err != nullptr) *err = "not a directory"; return -1; }
#if WINDOWS_OS
	return path_fs_list_detail_dir(path_fs_widen(dir), out, err);
#else
	return -1;
#endif
}

#if PATH_FS_TEST
#include <iostream>
int main()
{
	std::string out;

	if (CpathFs::canonical("..", out) == 0) std::cout << out << std::endl;
	return 0;
}
#endif
