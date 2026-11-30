#include "code_vcs.h"

#include <algorithm>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file/fileHash.h"

#if WINDOWS_OS
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <dirent.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#define CODE_VCS_MAX_FILE ((size_t)(64*1024*1024))//single object/file limit
#define CODE_VCS_MAX_PATH 4096
#define CODE_VCS_MAX_DEPTH 128
#define CODE_VCS_MAX_HEADER 64
#define CODE_VCS_MAX_REF 4096
#define CODE_VCS_MAX_MESSAGE ((size_t)(1024*1024))//commit message limit
#define CODE_VCS_MAX_DATE 253402300799LL//9999-12-31T23:59:59Z
#define CODE_VCS_DIFF_MAX ((size_t)(16*1024*1024))//diff skips a file whose side is larger
#define CODE_VCS_DIFF_MAX_LINES 200//changed output lines per file (cap, not counted as result)
#define CODE_VCS_DIFF_SIDE_LINES (CODE_VCS_DIFF_MAX_LINES / 2)//'-' / '+' output lines per file
#define CODE_VCS_BINARY_SCAN 8000//NUL inside the first bytes means binary
#define CODE_VCS_HEAD_DEFAULT "ref: refs/heads/master\n"
#define CODE_VCS_ZERO_SHA \
	"0000000000000000" "0000000000000000" "0000000000000000" "0000000000000000"//64 hex zeros
#define CODE_VCS_COMMIT_USAGE \
	"usage: commit -m <message> [--author <name <email>>] [--date \"<unix> <tz>\"] [-a]"
#define CODE_VCS_MERGE_USAGE \
	"usage: merge <branch-or-oid> [--ff-only] [--no-ff] [-m <message>]"
#define CODE_VCS_MERGE_MAX_LINES 20000//line cap of one three-way merge side
#define CODE_VCS_MERGE_MAX_CELLS 4000000//LCS table cap (base lines * side lines)
#define CODE_VCS_MERGE_MAX_WALK 1000000//ancestor walk visit cap

#if WINDOWS_OS
static const char code_vcs_sep = '\\';
#else
static const char code_vcs_sep = '/';
#endif

//is c a path separator (on Windows both '/' and '\\' are accepted)
static bool code_vcs_is_sep(char c)
{
#if WINDOWS_OS
	return c == '/' || c == '\\';
#else
	return c == '/';
#endif
}

static unsigned long code_vcs_pid()
{
#if WINDOWS_OS
	return (unsigned long)GetCurrentProcessId();
#else
	return (unsigned long)getpid();
#endif
}

//lexically normalize a path: separators, '.' and '..' components
static std::string code_vcs_normalize(const std::string &path)
{
	std::string p = path;
	std::string prefix;
	std::vector<std::string> parts;
	size_t min_keep = 0;
	size_t i = 0;
	size_t k;

	if (p.empty()) return std::string(".");
#if WINDOWS_OS
	for (k = 0; k < p.size(); ++k) if (p[k] == '/') p[k] = '\\';
	if (p.size() >= 2 && isalpha((unsigned char)p[0]) && p[1] == ':')
	{
		prefix.assign(p, 0, 2);
		i = 2;
		if (i < p.size() && p[i] == '\\')
		{
			prefix += '\\';
			++i;
		}
	}
	else if (p.size() >= 2 && p[0] == '\\' && p[1] == '\\')
	{
		prefix.assign("\\\\");//UNC: keep two leading separators, never pop server/share
		i = 2;
		min_keep = 2;
	}
	else if (!p.empty() && p[0] == '\\')
	{
		prefix.assign("\\");
		i = 1;
	}
#else
	if (!p.empty() && p[0] == '/')
	{
		prefix.assign("/");
		i = 1;
	}
#endif
	while (i <= p.size())
	{
		size_t j = i;
		std::string part;
		while (j < p.size() && !code_vcs_is_sep(p[j])) ++j;
		part = p.substr(i, j - i);
		if (part == "..")
		{
			if (parts.size() > min_keep && parts.back() != "..") parts.pop_back();
			else if (prefix.empty()) parts.push_back(part);
		}
		else if (!part.empty() && part != ".")
		{
			parts.push_back(part);
		}
		if (j >= p.size()) break;
		i = j + 1;
	}
	p = prefix;
	for (k = 0; k < parts.size(); ++k)
	{
		if (p.empty() || !code_vcs_is_sep(p[p.size() - 1])) p += code_vcs_sep;
		p += parts[k];
	}
	if (p.empty()) p = ".";
	return p;
}

static bool code_vcs_is_abs(const std::string &path)
{
#if WINDOWS_OS
	if (path.size() >= 2 && isalpha((unsigned char)path[0]) && path[1] == ':') return true;
	if (!path.empty() && code_vcs_is_sep(path[0])) return true;
	return false;
#else
	return !path.empty() && path[0] == '/';
#endif
}

static std::string code_vcs_join(const std::string &a, const std::string &b)
{
	if (a.empty()) return b;
	if (b.empty()) return a;
	if (code_vcs_is_sep(a[a.size() - 1])) return a + b;
	return a + code_vcs_sep + b;
}

//join a work-tree relative path (always '/') onto a native root path
static std::string code_vcs_native_path(const std::string &root, const std::string &rel)
{
	std::string full = root;
	size_t i;

	if (rel.empty()) return full;
	if (!full.empty() && !code_vcs_is_sep(full[full.size() - 1])) full += code_vcs_sep;
	for (i = 0; i < rel.size(); ++i)
	{
		full += (rel[i] == '/') ? code_vcs_sep : rel[i];
	}
	return full;
}

//parent directory of a path, empty string when there is no parent
static std::string code_vcs_parent(const std::string &path)
{
	std::string p = path;
	size_t i;
	size_t pos;

	if (p.empty()) return std::string();
	while (p.size() > 1 && code_vcs_is_sep(p[p.size() - 1]))
	{
#if WINDOWS_OS
		if (p.size() == 3 && p[1] == ':' && code_vcs_is_sep(p[2])) break;//keep "C:\"
#endif
		p.erase(p.size() - 1);
	}
	i = p.size();
	while (i > 0 && !code_vcs_is_sep(p[i - 1])) --i;
	if (i == 0) return std::string();//no separator at all: relative name
	pos = i - 1;
	if (pos == 0)
	{
		if (p.size() == 1) return std::string();//"/" has no parent
		return p.substr(0, 1);
	}
#if WINDOWS_OS
	if (pos == 2 && isalpha((unsigned char)p[0]) && p[1] == ':')
	{
		if (p.size() == 3) return std::string();//"C:\" has no parent
		return p.substr(0, 3);//"C:\"
	}
#endif
	return p.substr(0, pos);
}

static std::string code_vcs_get_cwd()
{
#if WINDOWS_OS
	char buf[CODE_VCS_MAX_PATH];
	DWORD n = GetCurrentDirectoryA((DWORD)sizeof(buf), buf);
	if (n == 0 || (size_t)n >= sizeof(buf)) return std::string();
	return code_vcs_normalize(std::string(buf));
#else
	char buf[CODE_VCS_MAX_PATH];
	if (getcwd(buf, sizeof(buf)) == nullptr) return std::string();
	return code_vcs_normalize(std::string(buf));
#endif
}

static bool code_vcs_dir_exists(const std::string &path)
{
	if (path.empty()) return false;
#if WINDOWS_OS
	{
		DWORD attr = GetFileAttributesA(path.c_str());
		if (attr == INVALID_FILE_ATTRIBUTES) return false;
		return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
	}
#else
	{
		struct stat st;
		if (stat(path.c_str(), &st) != 0) return false;
		return S_ISDIR(st.st_mode) != 0;
	}
#endif
}

static bool code_vcs_file_exists(const std::string &path)
{
	if (path.empty()) return false;
#if WINDOWS_OS
	{
		DWORD attr = GetFileAttributesA(path.c_str());
		if (attr == INVALID_FILE_ATTRIBUTES) return false;
		return (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
	}
#else
	{
		struct stat st;
		if (stat(path.c_str(), &st) != 0) return false;
		return S_ISREG(st.st_mode) != 0;
	}
#endif
}

//is the path itself a symbolic link / reparse point (never staged or followed by add)
static bool code_vcs_link_exists(const std::string &path)
{
	if (path.empty()) return false;
#if WINDOWS_OS
	{
		DWORD attr = GetFileAttributesA(path.c_str());
		if (attr == INVALID_FILE_ATTRIBUTES) return false;
		return (attr & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
	}
#else
	{
		struct stat st;
		if (lstat(path.c_str(), &st) != 0) return false;
		return S_ISLNK(st.st_mode) != 0;
	}
#endif
}

static int code_vcs_mkdir_one(const std::string &path)
{
#if WINDOWS_OS
	if (CreateDirectoryA(path.c_str(), nullptr) != 0) return 0;
	if (GetLastError() == ERROR_ALREADY_EXISTS && code_vcs_dir_exists(path)) return 0;
	return -1;
#else
	if (mkdir(path.c_str(), 0755) == 0) return 0;
	if (errno == EEXIST && code_vcs_dir_exists(path)) return 0;
	return -1;
#endif
}

//create path and all missing parents, idempotent
static int code_vcs_make_dirs(const std::string &path)
{
	std::string parent;

	if (path.empty()) return -1;
	if (code_vcs_dir_exists(path)) return 0;
	parent = code_vcs_parent(path);
	if (!parent.empty() && parent != path && !code_vcs_dir_exists(parent))
	{
		if (code_vcs_make_dirs(parent) != 0) return -1;
	}
	return code_vcs_mkdir_one(path);
}

static void code_vcs_trim(std::string &s)
{
	size_t b = 0;
	size_t e = s.size();
	while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
	while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
	s = s.substr(b, e - b);
}

static std::string code_vcs_lower(const std::string &s)
{
	std::string out = s;
	size_t i;
	for (i = 0; i < out.size(); ++i)
	{
		if (out[i] >= 'A' && out[i] <= 'Z') out[i] = (char)(out[i] - 'A' + 'a');
	}
	return out;
}

static bool code_vcs_is_sha(const std::string &s)
{
	size_t i;
	if (s.size() != 64) return false;
	for (i = 0; i < s.size(); ++i)
	{
		char c = s[i];
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
	}
	return true;
}

static bool code_vcs_parse_u64_dec(const std::string &s, unsigned long long &value)
{
	unsigned long long r = 0;
	size_t i;

	if (s.empty() || s.size() > 20) return false;
	for (i = 0; i < s.size(); ++i)
	{
		unsigned long long d;
		if (s[i] < '0' || s[i] > '9') return false;
		d = (unsigned long long)(s[i] - '0');
		if (r > (18446744073709551615ULL - d) / 10) return false;
		r = r * 10 + d;
	}
	value = r;
	return true;
}

//parse a non-negative decimal count (used by --max-count); no sign, no spaces
static bool code_vcs_parse_count(const std::string &s, long long &value)
{
	long long r = 0;
	size_t i;

	if (s.empty() || s.size() > 19) return false;
	for (i = 0; i < s.size(); ++i)
	{
		long long d;
		if (s[i] < '0' || s[i] > '9') return false;
		d = (long long)(s[i] - '0');
		if (r > (9223372036854775807LL - d) / 10) return false;
		r = r * 10 + d;
	}
	value = r;
	return true;
}

static void code_vcs_error(const std::string &msg)
{
	fprintf(stderr, "vcs_error: %s\n", msg.c_str());
}

static void code_vcs_warn(const std::string &msg)
{
	fprintf(stderr, "vcs_warn: %s\n", msg.c_str());
}

static int code_vcs_stream_size(FILE *fp, unsigned long long &size)
{
#if WINDOWS_OS
	long long pos;
	if (_fseeki64(fp, 0, SEEK_END) != 0) return -1;
	pos = _ftelli64(fp);
	if (pos < 0) return -1;
	size = (unsigned long long)pos;
	if (_fseeki64(fp, 0, SEEK_SET) != 0) return -1;
#else
	off_t pos;
	if (fseeko(fp, 0, SEEK_END) != 0) return -1;
	pos = ftello(fp);
	if (pos < 0) return -1;
	size = (unsigned long long)pos;
	if (fseeko(fp, 0, SEEK_SET) != 0) return -1;
#endif
	return 0;
}

static int code_vcs_write_stream(FILE *fp, const void *data, size_t size)
{
	const unsigned char *p = (const unsigned char *)data;
	size_t written = 0;

	while (written < size)
	{
		size_t n = fwrite(p + written, 1, size - written, fp);
		if (n == 0) return -1;
		written += n;
	}
	return 0;
}

static int code_vcs_write_file(const std::string &path, const void *data, size_t size)
{
	FILE *fp = fopen(path.c_str(), "wb");
	if (!fp) return -1;
	if (code_vcs_write_stream(fp, data, size) != 0)
	{
		fclose(fp);
		return -1;
	}
	if (fflush(fp) != 0)
	{
		fclose(fp);
		return -1;
	}
	if (fclose(fp) != 0) return -1;
	return 0;
}

//flush + fsync/_commit a stream, used before atomic renames
static int code_vcs_sync_stream(FILE *fp)
{
	if (fflush(fp) != 0) return -1;
#if WINDOWS_OS
	if (_commit(_fileno(fp)) != 0) return -1;
#else
	if (fsync(fileno(fp)) != 0) return -1;
#endif
	return 0;
}

//rename that replaces an existing target on both platforms
static int code_vcs_rename_replace(const std::string &from, const std::string &to)
{
#if WINDOWS_OS
	if (MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING) != 0) return 0;
	return -1;
#else
	return rename(from.c_str(), to.c_str());
#endif
}

//write a whole text file through an exclusively created "<path>.lock" + atomic replace;
//a leftover lock is a concurrency error (never auto-removed)
static int code_vcs_write_file_locked(const std::string &path, const std::string &data)
{
	std::string lock_path = path + ".lock";
	FILE *fp;

	fp = fopen(lock_path.c_str(), "wbx");//"x" == O_CREAT|O_EXCL / CREATE_NEW
	if (!fp)
	{
		code_vcs_error("path locked: " + lock_path);
		return 1;
	}
	if (code_vcs_write_stream(fp, data.empty() ? nullptr : data.data(), data.size()) != 0 ||
		code_vcs_sync_stream(fp) != 0)
	{
		code_vcs_error("can not write lock file: " + lock_path);
		fclose(fp);
		remove(lock_path.c_str());
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close lock file: " + lock_path);
		remove(lock_path.c_str());
		return 1;
	}
	if (code_vcs_rename_replace(lock_path, path) != 0)
	{
		code_vcs_error("can not rename lock file to: " + path);
		remove(lock_path.c_str());
		return 1;
	}
	return 0;
}

//create an exclusively opened temporary file in dir, "wbx" == O_CREAT|O_EXCL
static int code_vcs_open_temp(const std::string &dir, const char *prefix, std::string &path, FILE **out)
{
	static unsigned int counter = 0;
	unsigned long pid = code_vcs_pid();
	int attempt;

	if (!out) return -1;
	*out = nullptr;
	for (attempt = 0; attempt < 100; ++attempt)
	{
		char name[CODE_VCS_MAX_PATH];
		int n;
		FILE *fp;

		++counter;
		n = snprintf(name, sizeof(name), "%s%c%s%lu_%u.tmp", dir.c_str(), code_vcs_sep, prefix, pid, counter);
		if (n < 0 || (size_t)n >= sizeof(name)) return -1;
		fp = fopen(name, "wbx");
		if (fp)
		{
			path = name;
			*out = fp;
			return 0;
		}
	}
	return -1;
}

//parse "<type> <size>\0" from a raw object, return payload offset
static int code_vcs_parse_header(const std::vector<unsigned char> &blob, std::string &type,
	unsigned long long &payload_size, size_t &offset)
{
	size_t limit = blob.size() < CODE_VCS_MAX_HEADER ? blob.size() : CODE_VCS_MAX_HEADER;
	size_t nul = limit;
	size_t sp;
	std::string header;
	unsigned long long size = 0;
	size_t i;

	for (i = 0; i < limit; ++i)
	{
		if (blob[i] == 0)
		{
			nul = i;
			break;
		}
	}
	if (nul == limit) return -1;
	header.assign((const char *)&blob[0], nul);
	sp = header.find(' ');
	if (sp == std::string::npos || sp == 0 || sp + 1 >= header.size()) return -1;
	type = header.substr(0, sp);
	if (!code_vcs_parse_u64_dec(header.substr(sp + 1), size)) return -1;
	if ((unsigned long long)(blob.size() - nul - 1) != size) return -1;
	payload_size = size;
	offset = nul + 1;
	return 0;
}

//enumerate one directory: names + is_dir flags (reparse points and symlinks are skipped)
static int code_vcs_list_dir(const std::string &dir, std::vector<std::string> &names, std::vector<int> &is_dir)
{
	if (dir.empty() || dir.size() > CODE_VCS_MAX_PATH) return -1;
#if WINDOWS_OS
	{
		WIN32_FIND_DATAA data;
		HANDLE h;
		std::string pattern = dir + "\\*";

		h = FindFirstFileA(pattern.c_str(), &data);
		if (h == INVALID_HANDLE_VALUE) return -1;
		do
		{
			std::string name = data.cFileName;
			if (name == "." || name == "..") continue;
			if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
			names.push_back(name);
			is_dir.push_back((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 1 : 0);
		} while (FindNextFileA(h, &data));
		FindClose(h);
	}
#else
	{
		DIR *d = opendir(dir.c_str());
		struct dirent *ent;

		if (!d) return -1;
		while ((ent = readdir(d)) != nullptr)
		{
			std::string name = ent->d_name;
			std::string full;
			struct stat st;

			if (name == "." || name == "..") continue;
			full = code_vcs_join(dir, name);
			if (lstat(full.c_str(), &st) != 0) continue;
			if (S_ISLNK(st.st_mode)) continue;
			if (S_ISDIR(st.st_mode))
			{
				names.push_back(name);
				is_dir.push_back(1);
			}
			else if (S_ISREG(st.st_mode))
			{
				names.push_back(name);
				is_dir.push_back(0);
			}
		}
		closedir(d);
	}
#endif
	return 0;
}

static int code_vcs_hex_value(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

//decode a hex object name into raw bytes (tree entries store the raw digest)
static bool code_vcs_hex_to_bytes(const std::string &hex, std::vector<unsigned char> &bytes)
{
	size_t i;

	bytes.clear();
	if (hex.empty() || hex.size() % 2 != 0) return false;
	bytes.reserve(hex.size() / 2);
	for (i = 0; i < hex.size(); i += 2)
	{
		int hi = code_vcs_hex_value(hex[i]);
		int lo = code_vcs_hex_value(hex[i + 1]);
		if (hi < 0 || lo < 0) return false;
		bytes.push_back((unsigned char)((hi << 4) | lo));
	}
	return true;
}

//encode raw digest bytes (tree entries store the raw 32-byte oid) as lowercase hex
static std::string code_vcs_bytes_to_hex(const unsigned char *data, size_t size)
{
	static const char digits[] = "0123456789abcdef";
	std::string hex;
	size_t i;

	hex.reserve(size * 2);
	for (i = 0; i < size; ++i)
	{
		hex += digits[data[i] >> 4];
		hex += digits[data[i] & 0x0f];
	}
	return hex;
}

//git base_name_compare: raw name bytes, then end-of-name (or the virtual trailing '/' of a
//directory) decides, so "a.txt" < "a/" < "a0.txt" holds for a directory named "a"
static int code_vcs_base_name_compare(const std::string &a, bool a_dir,
	const std::string &b, bool b_dir)
{
	size_t len = a.size() < b.size() ? a.size() : b.size();
	unsigned char c1;
	unsigned char c2;
	int cmp;

	if (len > 0)
	{
		cmp = memcmp(a.data(), b.data(), len);
		if (cmp != 0) return cmp < 0 ? -1 : 1;
	}
	c1 = (a.size() > len) ? (unsigned char)a[len] : (unsigned char)0;
	c2 = (b.size() > len) ? (unsigned char)b[len] : (unsigned char)0;
	if (c1 == 0 && a_dir) c1 = (unsigned char)'/';
	if (c2 == 0 && b_dir) c2 = (unsigned char)'/';
	if (c1 < c2) return -1;
	if (c1 > c2) return 1;
	return 0;
}

static bool code_vcs_tree_entry_less(const code_vcs_tree_entry &a, const code_vcs_tree_entry &b)
{
	return code_vcs_base_name_compare(a.name, a.mode == "40000",
		b.name, b.mode == "40000") < 0;
}

//validate a work-tree relative path that goes into .code/index (separator is always '/')
static bool code_vcs_path_split(const std::string &path, std::vector<std::string> &parts)
{
	size_t i = 0;
	size_t total = 0;

	parts.clear();
	if (path.empty() || path.size() > CODE_VCS_MAX_PATH) return false;
	while (i <= path.size())
	{
		size_t j = i;
		size_t k;
		size_t len;

		while (j < path.size() && path[j] != '/') ++j;
		len = j - i;
		if (len == 0 || len > 255) return false;
		if (len == 1 && path[i] == '.') return false;
		if (len == 2 && path[i] == '.' && path[i + 1] == '.') return false;
		for (k = i; k < j; ++k)
		{
			unsigned char c = (unsigned char)path[k];
			if (c < 0x20 || c == 0x7f) return false;
		}
		parts.push_back(path.substr(i, len));
		total += len + 1;
		if (j >= path.size()) break;
		i = j + 1;
	}
	if (parts.size() > CODE_VCS_MAX_DEPTH || total > CODE_VCS_MAX_PATH) return false;
	return true;
}

//the repository directory itself is never checked out (a hand-crafted tree may contain it)
static bool code_vcs_is_repo_internal_path(const std::string &path)
{
	return path == ".code" || (path.size() > 6 && path.compare(0, 6, ".code/") == 0);
}

//a tree-entry path is only safe for checkout when it splits into valid components and does
//not smuggle a native separator into a name (tree names are raw bytes; '/' was already
//rejected by flatten_tree, a backslash matters on Windows)
static bool code_vcs_is_safe_worktree_path(const std::string &path)
{
	std::vector<std::string> parts;
	size_t i;

	if (!code_vcs_path_split(path, parts)) return false;
	for (i = 0; i < path.size(); ++i)
	{
		char c = path[i];

		if (c == '/') continue;//the work tree relative separator itself is expected
		if (code_vcs_is_sep(c)) return false;//e.g. '\\' on Windows smuggled into a name
	}
	return true;
}

//paths checkout never materializes nor deletes: repository internals and unsafe tree names
static bool code_vcs_is_checkout_skipped_path(const std::string &path)
{
	return code_vcs_is_repo_internal_path(path) || !code_vcs_is_safe_worktree_path(path);
}

//prepare a flattened tree file map for materialization: never write .code internals and
//refuse a tree name that would escape the work tree (e.g. '\\' smuggled into a name)
static int code_vcs_filter_tree_files(std::map<std::string, std::string> &files)
{
	std::map<std::string, std::string>::iterator it = files.begin();

	while (it != files.end())
	{
		if (code_vcs_is_repo_internal_path(it->first))
		{
			files.erase(it++);//the work tree materialization never writes .code
			continue;
		}
		if (!code_vcs_is_safe_worktree_path(it->first))
		{
			code_vcs_error("invalid tree path: " + it->first);
			return 1;
		}
		++it;
	}
	return 0;
}

//split raw payload bytes into lines (a trailing '\n' does not create an empty last line)
static void code_vcs_split_lines(const std::vector<unsigned char> &data, std::vector<std::string> &lines)
{
	size_t start = 0;
	size_t i;

	lines.clear();
	for (i = 0; i < data.size(); ++i)
	{
		if (data[i] == '\n')
		{
			lines.push_back(std::string((const char *)&data[start], i - start));
			start = i + 1;
		}
	}
	if (start < data.size()) lines.push_back(std::string((const char *)&data[start], data.size() - start));
}

//a NUL byte inside the first bytes means binary (diff skips it and counts skipped=K)
static bool code_vcs_payload_binary(const std::vector<unsigned char> &data)
{
	size_t limit = data.size() < CODE_VCS_BINARY_SCAN ? data.size() : CODE_VCS_BINARY_SCAN;
	size_t i;

	for (i = 0; i < limit; ++i)
	{
		if (data[i] == 0) return true;
	}
	return false;
}

//one text side split into lines; newline records whether the payload ends with '\n'
struct code_vcs_text_lines
{
	std::vector<std::string> lines;
	bool newline;
};

//split payload bytes into lines: a trailing '\n' terminates the last line instead of
//starting an empty one, and an empty payload has no line at all
static void code_vcs_split_text_lines(const std::vector<unsigned char> &data,
	code_vcs_text_lines &text)
{
	size_t start = 0;
	size_t i;

	text.lines.clear();
	text.newline = !data.empty() && data[data.size() - 1] == '\n';
	for (i = 0; i < data.size(); ++i)
	{
		if (data[i] == '\n')
		{
			text.lines.push_back(std::string((const char *)&data[start], i - start));
			start = i + 1;
		}
	}
	if (start < data.size())
	{
		text.lines.push_back(std::string((const char *)&data[start], data.size() - start));
	}
}

//longest common subsequence from base to one side: match[i] is the side index of the
//line matched to base line i, -1 when that base line was removed. 0 on success, 1 when
//the table would exceed the merge caps (the caller then falls back to prefix/suffix).
static int code_vcs_lcs_match(const std::vector<std::string> &base,
	const std::vector<std::string> &side, std::vector<int> &match)
{
	size_t n = base.size();
	size_t m = side.size();
	std::vector<unsigned short> table;
	size_t i;
	size_t j;

	match.assign(n, -1);
	if (n == 0 || m == 0) return 0;
	if (n > CODE_VCS_MERGE_MAX_LINES || m > CODE_VCS_MERGE_MAX_LINES) return 1;
	if (n > CODE_VCS_MERGE_MAX_CELLS / m) return 1;
	table.assign((n + 1) * (m + 1), 0);
	for (i = n; i > 0; --i)
	{
		size_t bi = i - 1;
		for (j = m; j > 0; --j)
		{
			size_t sj = j - 1;
			unsigned short value;

			if (base[bi] == side[sj])
			{
				value = (unsigned short)(table[(bi + 1) * (m + 1) + (sj + 1)] + 1);
			}
			else
			{
				unsigned short down = table[(bi + 1) * (m + 1) + sj];
				unsigned short right = table[bi * (m + 1) + (sj + 1)];
				value = down >= right ? down : right;
			}
			table[bi * (m + 1) + sj] = value;
		}
	}
	i = 0;
	j = 0;
	while (i < n && j < m)
	{
		if (base[i] == side[j] && table[i * (m + 1) + j] == table[(i + 1) * (m + 1) + (j + 1)] + 1)
		{
			match[i] = (int)j;
			++i;
			++j;
		}
		else if (table[(i + 1) * (m + 1) + j] >= table[i * (m + 1) + (j + 1)])
		{
			++i;
		}
		else
		{
			++j;
		}
	}
	return 0;
}

//fallback for oversized files: only a common prefix and suffix are matched, so any
//interior base line stays unmatched and both interior edits are compared as one segment
static void code_vcs_prefix_suffix_match(const std::vector<std::string> &base,
	const std::vector<std::string> &side, std::vector<int> &match)
{
	size_t n = base.size();
	size_t m = side.size();
	size_t prefix = 0;
	size_t suffix = 0;
	size_t k;

	match.assign(n, -1);
	while (prefix < n && prefix < m && base[prefix] == side[prefix]) ++prefix;
	while (suffix < n - prefix && suffix < m - prefix &&
		base[n - 1 - suffix] == side[m - 1 - suffix]) ++suffix;
	for (k = 0; k < prefix; ++k) match[k] = (int)k;
	for (k = 0; k < suffix; ++k) match[n - 1 - k] = (int)(m - 1 - k);
}

//append one resolved line segment to the merged line list
static void code_vcs_append_segment(const std::vector<std::string> &segment,
	std::vector<std::string> &out)
{
	out.insert(out.end(), segment.begin(), segment.end());
}

//resolve one gap between two anchors of the three-way line merge; false means conflict
static bool code_vcs_merge_segment(const std::vector<std::string> &base_segment,
	const std::vector<std::string> &ours_segment, const std::vector<std::string> &theirs_segment,
	std::vector<std::string> &out)
{
	if (ours_segment == theirs_segment)
	{
		code_vcs_append_segment(ours_segment, out);
		return true;
	}
	if (ours_segment == base_segment)
	{
		code_vcs_append_segment(theirs_segment, out);
		return true;
	}
	if (theirs_segment == base_segment)
	{
		code_vcs_append_segment(ours_segment, out);
		return true;
	}
	return false;
}

//three-way line merge of three blob payloads: 0 merged into out, 1 conflict (out empty),
//-1 merged result larger than the object limit. A side with a NUL byte is binary and
//never line-merged, so two different binary blobs stay a conflict; the trailing-newline
//convention of the file is merged like any other changed value.
static int code_vcs_merge3(const std::vector<unsigned char> &base,
	const std::vector<unsigned char> &ours, const std::vector<unsigned char> &theirs,
	std::vector<unsigned char> &out)
{
	code_vcs_text_lines base_text;
	code_vcs_text_lines ours_text;
	code_vcs_text_lines theirs_text;
	std::vector<int> base_ours;
	std::vector<int> base_theirs;
	std::vector<std::string> merged;
	bool newline = false;
	bool clean = true;
	size_t bi = 0;
	size_t oi = 0;
	size_t ti = 0;
	size_t anchor;
	size_t k;
	std::string text;

	out.clear();
	if (code_vcs_payload_binary(base) || code_vcs_payload_binary(ours) ||
		code_vcs_payload_binary(theirs))
	{
		return 1;
	}
	if (base.size() > CODE_VCS_MAX_FILE || ours.size() > CODE_VCS_MAX_FILE ||
		theirs.size() > CODE_VCS_MAX_FILE)
	{
		return 1;
	}
	code_vcs_split_text_lines(base, base_text);
	code_vcs_split_text_lines(ours, ours_text);
	code_vcs_split_text_lines(theirs, theirs_text);
	if (code_vcs_lcs_match(base_text.lines, ours_text.lines, base_ours) != 0)
	{
		code_vcs_prefix_suffix_match(base_text.lines, ours_text.lines, base_ours);
	}
	if (code_vcs_lcs_match(base_text.lines, theirs_text.lines, base_theirs) != 0)
	{
		code_vcs_prefix_suffix_match(base_text.lines, theirs_text.lines, base_theirs);
	}
	for (anchor = 0; anchor < base_text.lines.size(); ++anchor)
	{
		std::vector<std::string> base_segment;
		std::vector<std::string> ours_segment;
		std::vector<std::string> theirs_segment;

		if (base_ours[anchor] < 0 || base_theirs[anchor] < 0) continue;//gap end, not an anchor
		if ((size_t)base_ours[anchor] < oi || (size_t)base_theirs[anchor] < ti) continue;
		base_segment.assign(base_text.lines.begin() + bi, base_text.lines.begin() + anchor);
		ours_segment.assign(ours_text.lines.begin() + oi,
			ours_text.lines.begin() + base_ours[anchor]);
		theirs_segment.assign(theirs_text.lines.begin() + ti,
			theirs_text.lines.begin() + base_theirs[anchor]);
		if (!code_vcs_merge_segment(base_segment, ours_segment, theirs_segment, merged))
		{
			clean = false;
			break;
		}
		merged.push_back(base_text.lines[anchor]);
		bi = anchor + 1;
		oi = (size_t)base_ours[anchor] + 1;
		ti = (size_t)base_theirs[anchor] + 1;
	}
	if (clean)
	{
		std::vector<std::string> base_segment;
		std::vector<std::string> ours_segment;
		std::vector<std::string> theirs_segment;

		base_segment.assign(base_text.lines.begin() + bi, base_text.lines.end());
		ours_segment.assign(ours_text.lines.begin() + oi, ours_text.lines.end());
		theirs_segment.assign(theirs_text.lines.begin() + ti, theirs_text.lines.end());
		if (!code_vcs_merge_segment(base_segment, ours_segment, theirs_segment, merged))
		{
			clean = false;
		}
	}
	if (!clean)
	{
		out.clear();
		return 1;
	}
	if (ours_text.newline == theirs_text.newline) newline = ours_text.newline;
	else if (ours_text.newline == base_text.newline) newline = theirs_text.newline;
	else if (theirs_text.newline == base_text.newline) newline = ours_text.newline;
	else
	{
		out.clear();
		return 1;
	}
	//reassemble: lines separated by '\n' plus the trailing newline when one is kept
	for (k = 0; k < merged.size(); ++k)
	{
		if (k > 0) text += '\n';
		text += merged[k];
	}
	if (newline) text += '\n';
	if (text.size() > CODE_VCS_MAX_FILE)
	{
		out.clear();
		return -1;
	}
	out.assign(text.begin(), text.end());
	return 0;
}

//git-like default merge message when -m is omitted: branch name or commit oid
static std::string code_vcs_merge_message(const std::string &target, const std::string &oid)
{
	const char *prefix = "refs/heads/";
	size_t len = strlen(prefix);
	size_t slash;

	if (target.size() > len && target.compare(0, len, prefix) == 0)
	{
		return "Merge branch '" + target.substr(len) + "'";
	}
	slash = target.find('/');
	if (!code_vcs_is_sha(target) && slash == std::string::npos)
	{
		return "Merge branch '" + target + "'";
	}
	return "Merge commit '" + oid + "'";
}

//emit one simplified unified diff: '--- a/<path>', '+++ b/<path>', one '@@' hunk header,
//then '-' lines (old side) and '+' lines (new side); common prefix/suffix lines are trimmed,
//changed output is capped per file. Returns 0 emitted, 1 skipped (binary or oversized).
static int code_vcs_emit_diff(const std::string &path,
	const std::vector<unsigned char> &old_data, const std::vector<unsigned char> &new_data,
	unsigned long long &added, unsigned long long &removed, unsigned long long &skipped)
{
	std::vector<std::string> old_lines;
	std::vector<std::string> new_lines;
	size_t prefix = 0;
	size_t suffix = 0;
	size_t old_mid;
	size_t new_mid;
	size_t i;
	long long old_start;
	long long new_start;
	unsigned int emitted_neg = 0;
	unsigned int emitted_pos = 0;

	if (old_data.size() > CODE_VCS_DIFF_MAX || new_data.size() > CODE_VCS_DIFF_MAX ||
		code_vcs_payload_binary(old_data) || code_vcs_payload_binary(new_data))
	{
		++skipped;
		return 1;
	}
	code_vcs_split_lines(old_data, old_lines);
	code_vcs_split_lines(new_data, new_lines);
	while (prefix < old_lines.size() && prefix < new_lines.size() &&
		old_lines[prefix] == new_lines[prefix])
	{
		++prefix;
	}
	while (suffix < old_lines.size() - prefix && suffix < new_lines.size() - prefix &&
		old_lines[old_lines.size() - 1 - suffix] == new_lines[new_lines.size() - 1 - suffix])
	{
		++suffix;
	}
	old_mid = old_lines.size() - prefix - suffix;
	new_mid = new_lines.size() - prefix - suffix;
	if (old_mid == 0 && new_mid == 0) return 0;
	added += new_mid;
	removed += old_mid;
	old_start = (long long)prefix + (old_mid > 0 ? 1 : 0);
	new_start = (long long)prefix + (new_mid > 0 ? 1 : 0);
	printf("--- a/%s\n", path.c_str());
	printf("+++ b/%s\n", path.c_str());
	printf("@@ -%lld,%llu +%lld,%llu @@\n", old_start, (unsigned long long)old_mid,
		new_start, (unsigned long long)new_mid);
	for (i = 0; i < old_mid && emitted_neg < CODE_VCS_DIFF_SIDE_LINES; ++i, ++emitted_neg)
	{
		printf("-%s\n", old_lines[prefix + i].c_str());
	}
	for (i = 0; i < new_mid && emitted_pos < CODE_VCS_DIFF_SIDE_LINES; ++i, ++emitted_pos)
	{
		printf("+%s\n", new_lines[prefix + i].c_str());
	}
	return 0;
}

//first line of a text, trailing CR removed
static std::string code_vcs_first_line(const std::string &text)
{
	size_t end = text.find('\n');
	std::string line = (end == std::string::npos) ? text : text.substr(0, end);

	if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
	return line;
}

//strip trailing CR/LF before a commit message gets its single trailing '\n'
static void code_vcs_strip_trailing_newlines(std::string &text)
{
	while (!text.empty() && (text[text.size() - 1] == '\n' || text[text.size() - 1] == '\r'))
	{
		text.erase(text.size() - 1);
	}
}

static bool code_vcs_is_valid_ref_name(const std::string &name)
{
	size_t i;

	if (name.size() < 6 || name.size() > CODE_VCS_MAX_REF - 32) return false;
	if (name.compare(0, 5, "refs/") != 0) return false;
	if (name[name.size() - 1] == '/' || name[name.size() - 1] == '.') return false;
	if (name.find("..") != std::string::npos || name.find("//") != std::string::npos) return false;
	for (i = 0; i < name.size(); ++i)
	{
		unsigned char c = (unsigned char)name[i];
		if (c < 0x20 || c == 0x7f) return false;
		if (c == ' ' || c == '~' || c == '^' || c == ':' || c == '?' ||
			c == '*' || c == '[' || c == '\\') return false;
	}
	if (name.size() >= 5 && name.compare(name.size() - 5, 5, ".lock") == 0) return false;
	return true;
}

//a branch/tag short name under <prefix> ("refs/heads/" or "refs/tags/"); HEAD is reserved
static bool code_vcs_is_valid_short_ref_name(const std::string &prefix, const std::string &name)
{
	if (name.empty() || name == "HEAD") return false;
	if (name.size() > CODE_VCS_MAX_REF - prefix.size() - 2) return false;
	return code_vcs_is_valid_ref_name(prefix + name);
}

static bool code_vcs_is_valid_tz(const std::string &tz)
{
	size_t i;

	if (tz.size() != 5) return false;
	if (tz[0] != '+' && tz[0] != '-') return false;
	for (i = 1; i < tz.size(); ++i)
	{
		if (tz[i] < '0' || tz[i] > '9') return false;
	}
	if (atoi(tz.substr(1, 2).c_str()) > 23) return false;
	if (atoi(tz.substr(3, 2).c_str()) > 59) return false;
	return true;
}

//parse "<unix> <tz>"; a missing timezone falls back to "+0000"
static bool code_vcs_parse_date_text(const std::string &text, long long &date, std::string &tz)
{
	std::string value = text;
	std::string zone = "+0000";
	size_t sp;
	unsigned long long seconds = 0;

	code_vcs_trim(value);
	if (value.empty()) return false;
	sp = value.find_first_of(" \t");
	if (sp != std::string::npos)
	{
		std::string rest = value.substr(sp + 1);
		value = value.substr(0, sp);
		code_vcs_trim(value);
		code_vcs_trim(rest);
		if (rest.empty()) return false;
		zone = rest;
	}
	if (!code_vcs_parse_u64_dec(value, seconds)) return false;
	if (seconds > (unsigned long long)CODE_VCS_MAX_DATE) return false;
	if (!code_vcs_is_valid_tz(zone)) return false;
	date = (long long)seconds;
	tz = zone;
	return true;
}

//parse git ident text "<name> <email> <unix> <tz>"
static bool code_vcs_parse_ident_line(const std::string &text, std::string &name,
	std::string &email, long long &date, std::string &tz)
{
	size_t lt = text.find(" <");
	size_t gt;
	std::string rest;

	if (lt == std::string::npos) return false;
	gt = text.find("> ", lt + 2);
	if (gt == std::string::npos) return false;
	name = text.substr(0, lt);
	email = text.substr(lt + 2, gt - lt - 2);
	rest = text.substr(gt + 2);
	if (name.empty() || email.empty()) return false;
	return code_vcs_parse_date_text(rest, date, tz);
}

//format "<name> <email> <unix> <tz>", used for author/committer/reflog ident
static std::string code_vcs_ident_text(const code_vcs_ident &ident)
{
	char date[32];

	snprintf(date, sizeof(date), "%lld", ident.date);
	return ident.name + " <" + ident.email + "> " + date + " " + ident.tz;
}

static bool code_vcs_is_valid_ident_text(const std::string &text)
{
	size_t i;

	if (text.empty() || text.size() > 256) return false;
	for (i = 0; i < text.size(); ++i)
	{
		unsigned char c = (unsigned char)text[i];
		if (c < 0x20 || c == 0x7f) return false;
		if (c == '<' || c == '>') return false;
	}
	return true;
}

//accept "Name <email>" or a bare name (email then comes from env/default)
static bool code_vcs_parse_author_arg(const std::string &text, std::string &name,
	std::string &email)
{
	size_t lt = text.find('<');
	size_t gt;

	name.clear();
	email.clear();
	if (lt == std::string::npos)
	{
		name = text;
		code_vcs_trim(name);
		return !name.empty();
	}
	gt = text.find('>', lt + 1);
	if (gt == std::string::npos || gt + 1 != text.size()) return false;
	email = text.substr(lt + 1, gt - lt - 1);
	name = text.substr(0, lt);
	code_vcs_trim(name);
	code_vcs_trim(email);
	return !name.empty() && !email.empty();
}

int Ccode_vcs::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs";
	this->alias = "code_vcs";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	return 0;
}

Ccode_vcs::Ccode_vcs()
{
	this->my_init();
}

Ccode_vcs::~Ccode_vcs()
{
}

int Ccode_vcs::run(std::vector<std::string> &args)
{
	int ret;

	this->cwd = code_vcs_get_cwd();
	this->repo_root.clear();
	this->repo_dir.clear();
	if (this->cwd.empty())
	{
		code_vcs_error("can not get current working directory");
		ret = 1;
	}
	else if (args.empty())
	{
		code_vcs_error("missing subcommand (try: help)");
		ret = 1;
	}
	else
	{
		const std::string cmd = args[0];
		if (cmd == "init") ret = this->cmd_init(args);
		else if (cmd == "hash-object") ret = this->cmd_hash_object(args);
		else if (cmd == "cat-file") ret = this->cmd_cat_file(args);
		else if (cmd == "rev-parse") ret = this->cmd_rev_parse(args);
		else if (cmd == "status") ret = this->cmd_status(args);
		else if (cmd == "write-tree") ret = this->cmd_write_tree(args);
		else if (cmd == "add") ret = this->cmd_add(args);
		else if (cmd == "commit") ret = this->cmd_commit(args);
		else if (cmd == "log") ret = this->cmd_log(args);
		else if (cmd == "diff") ret = this->cmd_diff(args);
		else if (cmd == "rev-list") ret = this->cmd_rev_list(args);
		else if (cmd == "branch") ret = this->cmd_branch(args);
		else if (cmd == "tag") ret = this->cmd_tag(args);
		else if (cmd == "checkout") ret = this->cmd_checkout(args);
		else if (cmd == "merge") ret = this->cmd_merge(args);
		else if (cmd == "help" || cmd == "-h" || cmd == "--help" || cmd == "/?") ret = this->cmd_help();
		else
		{
			code_vcs_error("unknown subcommand: " + cmd);
			ret = 1;
		}
	}
	this->main_return_value = ret;
	return ret;
}

int Ccode_vcs::cmd_help()
{
	printf("usage:code_vcs <subcommand> [args]\n");
	printf("subcommands:\n");
	printf("  init [dir]              create the .code repository skeleton\n");
	printf("  hash-object [-w] <file> hash a blob, -w stores it in .code/objects\n");
	printf("  cat-file -t <sha>       print object type\n");
	printf("  cat-file -p <sha>       print object payload to stdout (meta goes to stderr)\n");
	printf("  rev-parse <rev>         resolve HEAD | refs/heads/<name> | <name>\n");
	printf("  status [--short]        compare work tree files with .code/index\n");
	printf("  status --porcelain      three-way HEAD/index/work tree status as XY lines\n");
	printf("  diff [--cached]         simplified line diff: work tree vs index, or index vs HEAD\n");
	printf("  rev-list [--max-count N] walk first-parent commit history from HEAD\n");
	printf("  add <path>...           hash blobs and stage them in .code/index\n");
	printf("  write-tree              build and write tree objects from the index\n");
	printf("  commit -m <msg> [-a]    write-tree + commit object + update refs/heads/master\n");
	printf("  log                     walk the commit history from HEAD\n");
	printf("  branch [<name> [<rev>]] list branches, or create refs/heads/<name> at <rev> (default HEAD)\n");
	printf("  tag [<name> [<rev>]] [-m <msg>]  list tags, or create a lightweight/annotated tag\n");
	printf("  checkout <branch|commit> switch branch or detach HEAD, overwrite the work tree\n");
	printf("  merge <branch|oid> [--ff-only] [--no-ff] [-m <msg>]  fast-forward or three-way merge\n");
	printf("  help                    print this help\n");
	return 0;
}

bool Ccode_vcs::find_repo()
{
	std::string dir = this->cwd;
	int depth = 0;

	this->repo_root.clear();
	this->repo_dir.clear();
	if (dir.empty()) return false;
	while (depth++ < CODE_VCS_MAX_DEPTH)
	{
		std::string parent;
		if (code_vcs_dir_exists(code_vcs_join(dir, ".code")))
		{
			this->repo_root = dir;
			this->repo_dir = code_vcs_join(dir, ".code");
			return true;
		}
		parent = code_vcs_parent(dir);
		if (parent.empty() || parent == dir) break;
		dir = parent;
	}
	return false;
}

std::string Ccode_vcs::object_path(const std::string &sha) const
{
	std::string dir = code_vcs_join(this->repo_dir, "objects");
	dir = code_vcs_join(dir, sha.substr(0, 2));
	return code_vcs_join(dir, sha.substr(2));
}

int Ccode_vcs::cmd_init(std::vector<std::string> &args)
{
	std::string root;
	std::string dot;
	std::string head;
	std::string index;

	if (args.size() > 2)
	{
		code_vcs_error("usage: init [dir]");
		return 1;
	}
	if (args.size() == 2 && !args[1].empty()) root = args[1];
	else root = this->cwd;
	if (!code_vcs_is_abs(root)) root = code_vcs_join(this->cwd, root);
	root = code_vcs_normalize(root);
	if (root.empty() || root.size() > CODE_VCS_MAX_PATH - 32)
	{
		code_vcs_error("invalid repository path");
		return 1;
	}
	dot = code_vcs_join(root, ".code");
	if (code_vcs_make_dirs(code_vcs_join(dot, "objects")) != 0 ||
		code_vcs_make_dirs(code_vcs_join(code_vcs_join(dot, "refs"), "heads")) != 0)
	{
		code_vcs_error("can not create repository directories under: " + root);
		return 1;
	}
	head = code_vcs_join(dot, "HEAD");
	if (!code_vcs_file_exists(head))
	{
		if (code_vcs_write_file(head, CODE_VCS_HEAD_DEFAULT, strlen(CODE_VCS_HEAD_DEFAULT)) != 0)
		{
			code_vcs_error("can not write HEAD: " + head);
			return 1;
		}
	}
	index = code_vcs_join(dot, "index");
	if (!code_vcs_file_exists(index))
	{
		if (code_vcs_write_file(index, "", 0) != 0)
		{
			code_vcs_error("can not write index: " + index);
			return 1;
		}
	}
	this->repo_root = root;
	this->repo_dir = dot;
	printf("vcs_init=ok repo=%s\n", root.c_str());
	return 0;
}

int Ccode_vcs::read_file(const std::string &path, std::vector<unsigned char> &out, size_t max_size)
{
	FILE *fp;
	unsigned long long size = 0;
	size_t got = 0;
	int ret = 0;

	out.clear();
	if (path.empty() || path.size() > CODE_VCS_MAX_PATH) return -1;
	fp = fopen(path.c_str(), "rb");
	if (!fp) return -1;
	if (code_vcs_stream_size(fp, size) != 0)
	{
		fclose(fp);
		return -1;
	}
	if (size > (unsigned long long)max_size)
	{
		fclose(fp);
		return 1;
	}
	out.assign((size_t)size, 0);
	while (got < out.size())
	{
		size_t n = fread(&out[got], 1, out.size() - got, fp);
		if (n == 0)
		{
			ret = -1;
			break;
		}
		got += n;
	}
	if (ret == 0 && ferror(fp)) ret = -1;
	if (fclose(fp) != 0 && ret == 0) ret = -1;
	if (ret != 0) out.clear();
	return ret;
}

int Ccode_vcs::read_text(const std::string &path, std::string &text, size_t max_size)
{
	std::vector<unsigned char> data;
	int ret;

	text.clear();
	ret = this->read_file(path, data, max_size);
	if (ret != 0) return ret;
	if (!data.empty()) text.assign((const char *)&data[0], data.size());
	return 0;
}

int Ccode_vcs::build_object(const std::string &type, const std::vector<unsigned char> &payload,
	std::vector<unsigned char> &object)
{
	char header[CODE_VCS_MAX_HEADER];
	int n;
	size_t size;

	if (type.empty() || type.size() > 16)
	{
		code_vcs_error("invalid object type: " + type);
		return 1;
	}
	if (payload.size() > CODE_VCS_MAX_FILE)
	{
		code_vcs_error("object payload too large (max 64 MiB)");
		return 1;
	}
	n = snprintf(header, sizeof(header), "%s %llu", type.c_str(), (unsigned long long)payload.size());
	if (n < 0 || (size_t)n >= sizeof(header)) return 1;
	size = (size_t)n + 1;
	object.clear();
	object.reserve(size + payload.size());
	object.insert(object.end(), header, header + n);
	object.push_back((unsigned char)0);
	object.insert(object.end(), payload.begin(), payload.end());
	return 0;
}

int Ccode_vcs::build_blob(const std::vector<unsigned char> &payload, std::vector<unsigned char> &blob)
{
	return this->build_object("blob", payload, blob);
}

int Ccode_vcs::hash_blob(const std::vector<unsigned char> &blob, std::string &sha)
{
	const char *tmp_dir;
	char hex[65];
	char path[CODE_VCS_MAX_PATH];
	std::string tmp_path;
	FILE *fp = nullptr;

	tmp_dir = getenv("TEMP");
	if (!tmp_dir) tmp_dir = getenv("TMP");
	if (!tmp_dir) tmp_dir = getenv("TMPDIR");
	if (!tmp_dir) tmp_dir = ".";
	if (strlen(tmp_dir) >= CODE_VCS_MAX_PATH - 64)
	{
		code_vcs_error("temporary directory path is too long");
		return 1;
	}
	if (code_vcs_open_temp(tmp_dir, "code_vcs_", tmp_path, &fp) != 0)
	{
		code_vcs_error("can not create temporary file under: " + std::string(tmp_dir));
		return 1;
	}
	if (code_vcs_write_stream(fp, blob.empty() ? nullptr : &blob[0], blob.size()) != 0 ||
		fflush(fp) != 0)
	{
		code_vcs_error("can not write temporary file: " + tmp_path);
		fclose(fp);
		remove(tmp_path.c_str());
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close temporary file: " + tmp_path);
		remove(tmp_path.c_str());
		return 1;
	}
	if (tmp_path.size() >= sizeof(path))
	{
		code_vcs_error("temporary file path is too long");
		remove(tmp_path.c_str());
		return 1;
	}
	memcpy(path, tmp_path.c_str(), tmp_path.size() + 1);
	if (CfileHash::sha256_hex(path, hex, sizeof(hex)) != 0)
	{
		code_vcs_error("sha256 failed for temporary file: " + tmp_path);
		remove(tmp_path.c_str());
		return 1;
	}
	if (remove(tmp_path.c_str()) != 0)
	{
		code_vcs_error("can not remove temporary file: " + tmp_path);
		return 1;
	}
	sha.assign(hex, 64);
	return 0;
}

int Ccode_vcs::hash_file_blob(const std::string &path, std::string &sha)
{
	std::vector<unsigned char> payload;
	std::vector<unsigned char> blob;
	int ret;

	ret = this->read_file(path, payload, CODE_VCS_MAX_FILE);
	if (ret != 0) return ret;
	if (this->build_blob(payload, blob) != 0) return -1;
	return this->hash_blob(blob, sha);
}

int Ccode_vcs::write_object(const std::string &type, const std::vector<unsigned char> &payload,
	std::string &oid)
{
	std::vector<unsigned char> object;

	oid.clear();
	if (this->repo_dir.empty())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->build_object(type, payload, object) != 0) return 1;
	if (this->hash_blob(object, oid) != 0) return 1;
	return this->store_object(oid, object);
}

int Ccode_vcs::store_object(const std::string &sha, const std::vector<unsigned char> &blob)
{
	std::string fan;
	std::string target;
	std::string tmp_path;
	FILE *fp = nullptr;
	int attempt;

	if (!code_vcs_is_sha(sha))
	{
		code_vcs_error("invalid object name: " + sha);
		return 1;
	}
	fan = code_vcs_join(code_vcs_join(this->repo_dir, "objects"), sha.substr(0, 2));
	target = code_vcs_join(fan, sha.substr(2));
	if (code_vcs_file_exists(target)) return 0;//content address: same name, same bytes
	if (code_vcs_make_dirs(fan) != 0)
	{
		code_vcs_error("can not create object directory: " + fan);
		return 1;
	}
	if (code_vcs_open_temp(fan, (sha.substr(2) + "_").c_str(), tmp_path, &fp) != 0)
	{
		code_vcs_error("can not create temporary object file under: " + fan);
		return 1;
	}
	if (code_vcs_write_stream(fp, blob.empty() ? nullptr : &blob[0], blob.size()) != 0 ||
		fflush(fp) != 0)
	{
		code_vcs_error("can not write object file: " + target);
		fclose(fp);
		remove(tmp_path.c_str());
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close object file: " + target);
		remove(tmp_path.c_str());
		return 1;
	}
	for (attempt = 0; attempt < 10; ++attempt)
	{
		if (rename(tmp_path.c_str(), target.c_str()) == 0) return 0;
		if (code_vcs_file_exists(target))//lost a write race, same address means same bytes
		{
			remove(tmp_path.c_str());
			return 0;
		}
	}
	code_vcs_error("can not rename object file to: " + target);
	remove(tmp_path.c_str());
	return 1;
}

int Ccode_vcs::read_object(const std::string &sha, std::vector<unsigned char> &blob)
{
	int ret;

	if (!code_vcs_is_sha(sha))
	{
		code_vcs_error("invalid object name: " + sha);
		return 1;
	}
	ret = this->read_file(this->object_path(sha), blob, CODE_VCS_MAX_FILE + CODE_VCS_MAX_HEADER);
	if (ret == 1)
	{
		code_vcs_error("object too large: " + sha);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("object not found: " + sha);
		return 1;
	}
	return 0;
}

int Ccode_vcs::read_object_any(const std::string &oid, std::string &type,
	std::vector<unsigned char> &payload)
{
	std::vector<unsigned char> object;
	unsigned long long payload_size = 0;
	size_t offset = 0;
	size_t size;

	type.clear();
	payload.clear();
	if (this->read_object(oid, object) != 0) return 1;
	if (code_vcs_parse_header(object, type, payload_size, offset) != 0)
	{
		code_vcs_error("corrupt object: " + oid);
		return 1;
	}
	size = (size_t)payload_size;
	if (size > 0) payload.assign(&object[offset], &object[offset] + size);
	return 0;
}

int Ccode_vcs::cmd_hash_object(std::vector<std::string> &args)
{
	int write_object = 0;
	std::string file;
	std::vector<unsigned char> payload;
	std::vector<unsigned char> blob;
	std::string sha;
	size_t i;
	int ret;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];
		if (a == "-w" || a == "--write") write_object = 1;
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else if (file.empty()) file = a;
		else
		{
			code_vcs_error("usage: hash-object [-w] <file>");
			return 1;
		}
	}
	if (file.empty())
	{
		code_vcs_error("usage: hash-object [-w] <file>");
		return 1;
	}
	ret = this->read_file(file, payload, CODE_VCS_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("file too large (max 64 MiB): " + file);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read file: " + file);
		return 1;
	}
	if (this->build_blob(payload, blob) != 0 || this->hash_blob(blob, sha) != 0) return 1;
	if (write_object)
	{
		if (!this->find_repo())
		{
			code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
			return 1;
		}
		if (this->store_object(sha, blob) != 0) return 1;
		printf("vcs_hash=ok sha256=%s stored=1\n", sha.c_str());
	}
	else
	{
		printf("vcs_hash=ok sha256=%s stored=0\n", sha.c_str());
	}
	return 0;
}

int Ccode_vcs::cmd_cat_file(std::vector<std::string> &args)
{
	const char *mode = nullptr;
	std::string rev;
	std::string sha;
	std::vector<unsigned char> blob;
	std::string type;
	unsigned long long payload_size = 0;
	size_t offset = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "-t") mode = "t";
		else if (args[i] == "-p") mode = "p";
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
		else if (rev.empty()) rev = args[i];
		else
		{
			code_vcs_error("usage: cat-file -t|-p <sha>");
			return 1;
		}
	}
	if (!mode || rev.empty())
	{
		code_vcs_error("usage: cat-file -t|-p <sha>");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (code_vcs_is_sha(rev))
	{
		sha = code_vcs_lower(rev);
	}
	else if (this->resolve_rev(rev, sha) != 0)
	{
		code_vcs_error("unknown revision: " + rev);
		return 1;
	}
	if (this->read_object(sha, blob) != 0) return 1;
	if (code_vcs_parse_header(blob, type, payload_size, offset) != 0)
	{
		code_vcs_error("corrupt object: " + sha);
		return 1;
	}
	if (0 == strcmp(mode, "t"))
	{
		printf("vcs_type=%s\n", type.c_str());
		return 0;
	}
#if WINDOWS_OS
	//payload is raw bytes: switch stdout to binary so '\n' is not translated to CRLF
	if (_setmode(_fileno(stdout), _O_BINARY) == -1)
	{
		code_vcs_error("can not set stdout to binary mode");
		return 1;
	}
#endif
	if (payload_size > 0)
	{
		if (fwrite(&blob[offset], 1, (size_t)payload_size, stdout) != (size_t)payload_size)
		{
			code_vcs_error("can not write object payload to stdout");
			return 1;
		}
	}
	if (fflush(stdout) != 0)
	{
		code_vcs_error("can not flush stdout");
		return 1;
	}
	fprintf(stderr, "vcs_cat=ok type=%s size=%llu\n", type.c_str(), payload_size);
	return 0;
}

int Ccode_vcs::resolve_rev(const std::string &rev, std::string &sha)
{
	std::string ref;
	std::string text;
	std::string ref_path;

	if (rev.empty()) return -1;
	if (rev == "HEAD")
	{
		if (this->read_text(code_vcs_join(this->repo_dir, "HEAD"), text, CODE_VCS_MAX_REF) != 0) return -1;
		code_vcs_trim(text);
		if (text.size() >= 4 && text.compare(0, 4, "ref:") == 0)
		{
			ref = text.substr(4);
			code_vcs_trim(ref);
			if (ref.size() <= 5 || ref.compare(0, 5, "refs/") != 0) return -1;
			ref_path = code_vcs_join(this->repo_dir, ref);
		}
		else
		{
			if (!code_vcs_is_sha(text)) return -1;
			sha = code_vcs_lower(text);
			return 0;
		}
	}
	else if (code_vcs_is_sha(rev))
	{
		sha = code_vcs_lower(rev);
		return 0;
	}
	else if (rev.size() >= 5 && rev.compare(0, 5, "refs/") == 0)
	{
		ref_path = code_vcs_join(this->repo_dir, rev);
	}
	else if (rev.find('/') == std::string::npos)
	{
		ref_path = code_vcs_join(code_vcs_join(code_vcs_join(this->repo_dir, "refs"), "heads"), rev);
	}
	else
	{
		return -1;//only refs/... and short head names are supported
	}
	if (this->read_text(ref_path, text, CODE_VCS_MAX_REF) != 0) return -1;
	code_vcs_trim(text);
	if (!code_vcs_is_sha(text)) return -1;
	sha = code_vcs_lower(text);
	return 0;
}

int Ccode_vcs::read_head(std::string &ref_name, std::string &sha)
{
	std::string text;
	std::string path = code_vcs_join(this->repo_dir, "HEAD");
	std::string ref_path;

	ref_name.clear();
	sha.clear();
	if (this->read_text(path, text, CODE_VCS_MAX_REF) != 0)
	{
		code_vcs_error("can not read HEAD: " + path);
		return -1;
	}
	code_vcs_trim(text);
	if (text.size() >= 4 && text.compare(0, 4, "ref:") == 0)
	{
		ref_name = text.substr(4);
		code_vcs_trim(ref_name);
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			code_vcs_error("invalid HEAD ref: " + ref_name);
			return -1;
		}
		ref_path = code_vcs_join(this->repo_dir, ref_name);
		if (!code_vcs_file_exists(ref_path)) return 0;//unborn branch: no parent yet
		if (this->read_text(ref_path, text, CODE_VCS_MAX_REF) != 0)
		{
			code_vcs_error("can not read ref: " + ref_name);
			return -1;
		}
		code_vcs_trim(text);
		if (!code_vcs_is_sha(text))
		{
			code_vcs_error("invalid ref value: " + ref_name);
			return -1;
		}
		sha = code_vcs_lower(text);
		return 0;
	}
	if (!code_vcs_is_sha(text))
	{
		code_vcs_error("invalid HEAD: " + path);
		return -1;
	}
	sha = code_vcs_lower(text);
	return 1;//detached HEAD
}

int Ccode_vcs::append_reflog(const std::string &path, const std::string &old_sha,
	const std::string &new_sha, const std::string &ident_line, const std::string &message)
{
	std::string parent = code_vcs_parent(path);
	std::string old_value = old_sha.empty() ? std::string(CODE_VCS_ZERO_SHA) : old_sha;
	std::string subject = code_vcs_first_line(message);
	std::string line = old_value + " " + new_sha + " " + ident_line;
	FILE *fp;

	if (!subject.empty())
	{
		line += "\t";
		line += subject;
	}
	line += "\n";
	if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
	{
		code_vcs_error("can not create reflog directory: " + parent);
		return 1;
	}
	fp = fopen(path.c_str(), "ab");
	if (!fp)
	{
		code_vcs_error("can not open reflog: " + path);
		return 1;
	}
	if (code_vcs_write_stream(fp, line.data(), line.size()) != 0 ||
		code_vcs_sync_stream(fp) != 0)
	{
		code_vcs_error("can not write reflog: " + path);
		fclose(fp);
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close reflog: " + path);
		return 1;
	}
	return 0;
}

int Ccode_vcs::update_ref_atomic(const std::string &ref_name, const std::string &new_sha,
	const std::string &old_sha, const std::string &ident_line, const std::string &message)
{
	std::string path;
	std::string parent;
	std::string lock_path;
	std::string text;
	FILE *fp;

	if (!code_vcs_is_sha(new_sha))
	{
		code_vcs_error("invalid ref value: " + new_sha);
		return 1;
	}
	if (ref_name == "HEAD")
	{
		path = code_vcs_join(this->repo_dir, "HEAD");
	}
	else
	{
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			code_vcs_error("invalid ref name: " + ref_name);
			return 1;
		}
		path = code_vcs_join(this->repo_dir, ref_name);
	}
	parent = code_vcs_parent(path);
	if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
	{
		code_vcs_error("can not create ref directory: " + parent);
		return 1;
	}
	lock_path = path + ".lock";
	fp = fopen(lock_path.c_str(), "wbx");//lock: O_CREAT|O_EXCL / CREATE_NEW
	if (!fp)
	{
		code_vcs_error("ref locked: " + ref_name);
		return 1;
	}
	text = new_sha + "\n";
	if (code_vcs_write_stream(fp, text.data(), text.size()) != 0 ||
		code_vcs_sync_stream(fp) != 0)
	{
		code_vcs_error("can not write ref lock: " + lock_path);
		fclose(fp);
		remove(lock_path.c_str());
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close ref lock: " + lock_path);
		remove(lock_path.c_str());
		return 1;
	}
	//reflogs are appended before the rename: a failure leaves the old ref value in place
	if (this->append_reflog(code_vcs_join(this->repo_dir, "logs/HEAD"),
		old_sha, new_sha, ident_line, message) != 0)
	{
		remove(lock_path.c_str());
		return 1;
	}
	if (ref_name != "HEAD" &&
		this->append_reflog(code_vcs_join(this->repo_dir, code_vcs_join("logs", ref_name)),
			old_sha, new_sha, ident_line, message) != 0)
	{
		remove(lock_path.c_str());
		return 1;
	}
	if (code_vcs_rename_replace(lock_path, path) != 0)
	{
		code_vcs_error("can not rename ref lock to: " + path);
		remove(lock_path.c_str());
		return 1;
	}
	return 0;
}

//refs/*: existence test that never follows a leftover ".lock" file
bool Ccode_vcs::ref_exists(const std::string &ref_name)
{
	if (!code_vcs_is_valid_ref_name(ref_name)) return false;
	return code_vcs_file_exists(code_vcs_join(this->repo_dir, ref_name));
}

//create a ref that must not exist yet: validate, then exclusive "<ref>.lock" + rename
//(a leftover lock or a concurrent creator is a hard error, never silently overwritten)
int Ccode_vcs::create_ref_locked(const std::string &ref_name, const std::string &sha)
{
	std::string path;
	std::string parent;

	if (!code_vcs_is_sha(sha))
	{
		code_vcs_error("invalid ref value: " + sha);
		return 1;
	}
	if (!code_vcs_is_valid_ref_name(ref_name))
	{
		code_vcs_error("invalid ref name: " + ref_name);
		return 1;
	}
	path = code_vcs_join(this->repo_dir, ref_name);
	parent = code_vcs_parent(path);
	if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
	{
		code_vcs_error("can not create ref directory: " + parent);
		return 1;
	}
	return code_vcs_write_file_locked(path, sha + "\n");
}

//HEAD is not a normal ref: symbolic text "ref: refs/heads/<name>" or a detached oid line
int Ccode_vcs::write_head_atomic(const std::string &text)
{
	return code_vcs_write_file_locked(code_vcs_join(this->repo_dir, "HEAD"), text);
}

//resolve a revision that must name a commit; an empty rev means HEAD (unborn => no commits yet)
int Ccode_vcs::resolve_commit(const std::string &rev, std::string &oid)
{
	std::string use = rev.empty() ? std::string("HEAD") : rev;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;

	oid.clear();
	if (use == "HEAD")
	{
		std::string head_ref;
		std::string head_sha;
		int ret = this->read_head(head_ref, head_sha);

		if (ret < 0) return 1;
		if (head_sha.empty())
		{
			code_vcs_error("no commits yet");
			return 1;
		}
		oid = head_sha;
	}
	else if (this->resolve_rev(use, oid) != 0)
	{
		code_vcs_error("unknown revision: " + use);
		return 1;
	}
	if (!code_vcs_file_exists(this->object_path(oid)))
	{
		code_vcs_error("unknown revision: " + use);
		return 1;
	}
	if (this->read_object_any(oid, type, payload) != 0) return 1;
	if (type != "commit")
	{
		code_vcs_error("not a commit: " + oid);
		return 1;
	}
	return this->parse_commit(oid, payload, commit);
}

//list refs under "<repo>/.code/<prefix>" ("refs/heads" or "refs/tags"): full name => lower oid
int Ccode_vcs::list_refs(const std::string &prefix, std::map<std::string, std::string> &refs)
{
	std::string dir = code_vcs_join(this->repo_dir, prefix);

	refs.clear();
	if (!code_vcs_dir_exists(dir)) return 0;//no branch/tag yet is not an error
	return this->walk_refs(dir, prefix, refs, 0);
}

int Ccode_vcs::walk_refs(const std::string &dir, const std::string &prefix,
	std::map<std::string, std::string> &refs, int depth)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_warn("ref directory too deep, skipped: " + dir);
		return 0;
	}
	if (code_vcs_list_dir(dir, names, is_dir) != 0)
	{
		if (depth == 0)
		{
			code_vcs_error("can not open ref directory: " + dir);
			return 1;
		}
		code_vcs_warn("can not open ref directory: " + dir);
		return 0;
	}
	for (i = 0; i < names.size(); ++i)
	{
		std::string ref_name = prefix + "/" + names[i];
		std::string full = code_vcs_join(dir, names[i]);
		std::string text;
		std::string sha;

		if (names[i].size() >= 5 && names[i].compare(names[i].size() - 5, 5, ".lock") == 0) continue;
		if (is_dir[i])
		{
			if (this->walk_refs(full, ref_name, refs, depth + 1) != 0) return 1;
			continue;
		}
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			code_vcs_warn("invalid ref name, skipped: " + ref_name);
			continue;
		}
		if (this->read_text(full, text, CODE_VCS_MAX_REF) != 0)
		{
			code_vcs_warn("can not read ref, skipped: " + ref_name);
			continue;
		}
		code_vcs_trim(text);
		if (!code_vcs_is_sha(text))
		{
			code_vcs_warn("invalid ref value, skipped: " + ref_name);
			continue;
		}
		refs[ref_name] = code_vcs_lower(text);
	}
	return 0;
}

//follow the "object <oid>" header of tag objects until a non-tag object is reached
int Ccode_vcs::peel_tag(const std::string &oid, std::string &peeled)
{
	std::string current = oid;
	int depth = 0;

	peeled.clear();
	while (depth++ < 32)
	{
		std::string type;
		std::vector<unsigned char> payload;
		std::string text;
		size_t end;

		if (this->read_object_any(current, type, payload) != 0) return 1;
		if (type != "tag")
		{
			peeled = current;
			return 0;
		}
		if (!payload.empty()) text.assign((const char *)&payload[0], payload.size());
		if (text.compare(0, 7, "object ") != 0) return 1;
		end = text.find('\n', 7);
		if (end == std::string::npos) end = text.size();
		current = code_vcs_lower(text.substr(7, end - 7));
		if (!code_vcs_is_sha(current)) return 1;
	}
	return 1;
}

int Ccode_vcs::cmd_rev_parse(std::vector<std::string> &args)
{
	std::string rev;
	std::string sha;

	if (args.size() != 2 || args[1].empty())
	{
		code_vcs_error("usage: rev-parse <rev>");
		return 1;
	}
	rev = args[1];
	code_vcs_trim(rev);
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->resolve_rev(rev, sha) != 0)
	{
		code_vcs_error("unknown revision: " + rev);
		return 1;
	}
	printf("vcs_rev=%s\n", sha.c_str());
	return 0;
}

int Ccode_vcs::load_index(std::map<std::string, std::string> &index)
{
	std::string path = code_vcs_join(this->repo_dir, "index");
	std::string text;
	size_t pos = 0;
	unsigned int line_no = 0;

	index.clear();
	if (!code_vcs_file_exists(path)) return 0;//missing index means empty index
	if (this->read_text(path, text, CODE_VCS_MAX_FILE) != 0)
	{
		code_vcs_error("can not read index: " + path);
		return 1;
	}
	while (pos <= text.size())
	{
		size_t end = text.find('\n', pos);
		std::string line;
		size_t sp;

		++line_no;
		if (end == std::string::npos)
		{
			line = text.substr(pos);
			pos = text.size() + 1;
		}
		else
		{
			line = text.substr(pos, end - pos);
			pos = end + 1;
		}
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (line.empty()) continue;
		sp = line.find(' ');
		if (sp == std::string::npos || sp == 0 || sp + 1 >= line.size() ||
			!code_vcs_is_sha(line.substr(0, sp)))
		{
			char num[32];
			snprintf(num, sizeof(num), "%u", line_no);
			code_vcs_error("invalid index line " + std::string(num) + ": " + line);
			return 1;
		}
		index[line.substr(sp + 1)] = code_vcs_lower(line.substr(0, sp));
	}
	return 0;
}

int Ccode_vcs::save_index(const std::map<std::string, std::string> &index)
{
	std::string text;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> parts;

	for (it = index.begin(); it != index.end(); ++it)
	{
		if (!code_vcs_is_sha(it->second))
		{
			code_vcs_error("invalid index object name: " + it->second);
			return 1;
		}
		if (!code_vcs_path_split(it->first, parts))
		{
			code_vcs_error("invalid index path: " + it->first);
			return 1;
		}
		text += it->second;
		text += ' ';
		text += it->first;
		text += '\n';
	}
	return code_vcs_write_file_locked(code_vcs_join(this->repo_dir, "index"), text);
}

int Ccode_vcs::rel_from_root(const std::string &path, std::string &rel)
{
	std::string full = code_vcs_normalize(path);
	std::string root = code_vcs_normalize(this->repo_root);
	size_t root_len = root.size();
	size_t i;
	bool same = true;

	rel.clear();
	if (full.empty() || root.empty() || full.size() < root_len) return -1;
#if WINDOWS_OS
	for (i = 0; i < root_len; ++i)
	{
		char a = full[i];
		char b = root[i];
		if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
		if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
		if (a != b)
		{
			same = false;
			break;
		}
	}
#else
	if (root_len > 0 && full.compare(0, root_len, root) != 0) same = false;
#endif
	if (!same) return -1;
	if (full.size() > root_len)
	{
		if (!code_vcs_is_sep(full[root_len])) return -1;
		rel = full.substr(root_len + 1);
	}
	for (i = 0; i < rel.size(); ++i)
	{
		if (code_vcs_is_sep(rel[i])) rel[i] = '/';
	}
	while (!rel.empty() && rel[rel.size() - 1] == '/') rel.erase(rel.size() - 1);
	if (rel.size() > CODE_VCS_MAX_PATH) return -1;
	return 0;
}

int Ccode_vcs::add_file(const std::string &full, const std::string &rel,
	std::map<std::string, std::string> &changes)
{
	std::vector<std::string> parts;
	std::vector<unsigned char> payload;
	std::vector<unsigned char> blob;
	std::string sha;
	int ret;

	if (!code_vcs_path_split(rel, parts))
	{
		code_vcs_error("invalid index path: " + rel);
		return 1;
	}
	if (code_vcs_link_exists(full))
	{
		code_vcs_error("can not add symbolic link: " + rel);
		return 1;
	}
	ret = this->read_file(full, payload, CODE_VCS_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("file too large (max 64 MiB): " + rel);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read file: " + rel);
		return 1;
	}
	if (this->build_object("blob", payload, blob) != 0 || this->hash_blob(blob, sha) != 0) return 1;
	if (this->store_object(sha, blob) != 0) return 1;
	changes[rel] = sha;
	return 0;
}

int Ccode_vcs::walk_add(const std::string &dir, const std::string &rel, int depth,
	std::map<std::string, std::string> &changes)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_error("directory too deep: " + dir);
		return 1;
	}
	if (code_vcs_list_dir(dir, names, is_dir) != 0)
	{
		code_vcs_error("can not open directory: " + dir);
		return 1;
	}
	for (i = 0; i < names.size(); ++i)
	{
		std::string child_rel = rel.empty() ? names[i] : rel + "/" + names[i];
		std::string full = code_vcs_join(dir, names[i]);

		if (rel.empty() && depth == 0 && names[i] == ".code") continue;//never stage the repository
		if (full.size() > CODE_VCS_MAX_PATH)
		{
			code_vcs_error("path too long: " + child_rel);
			return 1;
		}
		if (is_dir[i])
		{
			if (this->walk_add(full, child_rel, depth + 1, changes) != 0) return 1;
		}
		else if (this->add_file(full, child_rel, changes) != 0) return 1;
	}
	return 0;
}

int Ccode_vcs::add_path(const std::string &arg, std::map<std::string, std::string> &changes)
{
	std::string full;
	std::string rel;
	bool is_dir;
	int ret;

	if (arg.empty())
	{
		code_vcs_error("path not found: " + arg);
		return 1;
	}
	if (code_vcs_is_abs(arg)) full = code_vcs_normalize(arg);
	else full = code_vcs_normalize(code_vcs_join(this->cwd, arg));
	is_dir = code_vcs_dir_exists(full);
	if (!is_dir && !code_vcs_file_exists(full))
	{
		code_vcs_error("path not found: " + arg);
		return 1;
	}
	if (code_vcs_link_exists(full))
	{
		code_vcs_error("can not add symbolic link: " + arg);
		return 1;
	}
	if (this->rel_from_root(full, rel) != 0)
	{
		code_vcs_error("path is outside repository: " + arg);
		return 1;
	}
	if (rel == ".code" || (rel.size() >= 6 && rel.compare(0, 6, ".code/") == 0))
	{
		code_vcs_error("can not add repository internals: " + rel);
		return 1;
	}
	if (!rel.empty())
	{
		//reject a path that reaches the work tree through any symlink/reparse component
		std::vector<std::string> parts;
		std::string check = this->repo_root;
		size_t i;

		if (!code_vcs_path_split(rel, parts))
		{
			code_vcs_error("invalid index path: " + rel);
			return 1;
		}
		for (i = 0; i < parts.size(); ++i)
		{
			check = code_vcs_join(check, parts[i]);
			if (code_vcs_link_exists(check))
			{
				code_vcs_error("can not add symbolic link: " + rel);
				return 1;
			}
		}
	}
	if (is_dir) return this->walk_add(full, rel, 0, changes);
	ret = this->add_file(full, rel, changes);
	return ret;
}

int Ccode_vcs::cmd_add(std::vector<std::string> &args)
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> changes;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> targets;
	size_t i;

	if (args.size() < 2)
	{
		code_vcs_error("usage: add <path>...");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	for (i = 1; i < args.size(); ++i)
	{
		std::string full;

		if (args[i].empty())
		{
			code_vcs_error("path not found: " + args[i]);
			return 1;
		}
		full = code_vcs_is_abs(args[i]) ? code_vcs_normalize(args[i]) :
			code_vcs_normalize(code_vcs_join(this->cwd, args[i]));
		if (!code_vcs_file_exists(full) && !code_vcs_dir_exists(full))
		{
			code_vcs_error("path not found: " + args[i]);
			return 1;
		}
		targets.push_back(args[i]);
	}
	if (this->load_index(index) != 0) return 1;
	for (i = 0; i < targets.size(); ++i)
	{
		if (this->add_path(targets[i], changes) != 0) return 1;
	}
	if (!changes.empty())
	{
		for (it = changes.begin(); it != changes.end(); ++it) index[it->first] = it->second;
		if (this->save_index(index) != 0) return 1;
	}
	for (it = changes.begin(); it != changes.end(); ++it)
	{
		printf("vcs_add_line %s %s\n", it->second.c_str(), it->first.c_str());
	}
	printf("vcs_add=ok added=%u\n", (unsigned int)changes.size());
	return 0;
}

//flat path -> blob map (index or a merged tree) into the nested in-memory tree
int Ccode_vcs::build_files_tree(const std::map<std::string, std::string> &files,
	code_vcs_tree_node &root, size_t &count)
{
	std::map<std::string, std::string>::const_iterator it;

	root.files.clear();
	root.dirs.clear();
	count = 0;
	for (it = files.begin(); it != files.end(); ++it)
	{
		std::vector<std::string> parts;
		code_vcs_tree_node *node = &root;
		size_t i;

		if (!code_vcs_path_split(it->first, parts))
		{
			code_vcs_error("invalid index path: " + it->first);
			return 1;
		}
		for (i = 0; i + 1 < parts.size(); ++i)
		{
			if (node->files.find(parts[i]) != node->files.end())
			{
				code_vcs_error("index path conflict: " + it->first);
				return 1;
			}
			node = &node->dirs[parts[i]];
		}
		if (node->dirs.find(parts[parts.size() - 1]) != node->dirs.end())
		{
			code_vcs_error("index path conflict: " + it->first);
			return 1;
		}
		node->files[parts[parts.size() - 1]] = it->second;
		++count;
	}
	return 0;
}

int Ccode_vcs::build_index_tree(code_vcs_tree_node &root, size_t &files)
{
	std::map<std::string, std::string> index;

	files = 0;
	if (this->load_index(index) != 0) return 1;
	return this->build_files_tree(index, root, files);
}

int Ccode_vcs::write_tree_node(code_vcs_tree_node &node, size_t &trees, std::string &oid)
{
	std::vector<code_vcs_tree_entry> entries;
	std::map<std::string, std::string>::const_iterator fit;
	std::map<std::string, code_vcs_tree_node>::iterator dit;
	std::vector<unsigned char> payload;
	size_t i;

	oid.clear();
	for (fit = node.files.begin(); fit != node.files.end(); ++fit)
	{
		code_vcs_tree_entry entry;
		entry.mode = "100644";
		entry.name = fit->first;
		entry.oid = fit->second;
		entries.push_back(entry);
	}
	for (dit = node.dirs.begin(); dit != node.dirs.end(); ++dit)
	{
		code_vcs_tree_entry entry;
		std::string child_oid;

		if (this->write_tree_node(dit->second, trees, child_oid) != 0) return 1;
		entry.mode = "40000";
		entry.name = dit->first;
		entry.oid = child_oid;
		entries.push_back(entry);
	}
	std::sort(entries.begin(), entries.end(), code_vcs_tree_entry_less);
	for (i = 0; i < entries.size(); ++i)
	{
		std::vector<unsigned char> raw;
		size_t k;

		if (!code_vcs_hex_to_bytes(entries[i].oid, raw) || raw.size() != 32)
		{
			code_vcs_error("invalid tree entry object name: " + entries[i].oid);
			return 1;
		}
		payload.insert(payload.end(), entries[i].mode.begin(), entries[i].mode.end());
		payload.push_back((unsigned char)' ');
		payload.insert(payload.end(), entries[i].name.begin(), entries[i].name.end());
		payload.push_back((unsigned char)0);
		for (k = 0; k < raw.size(); ++k) payload.push_back(raw[k]);
	}
	if (this->write_object("tree", payload, oid) != 0) return 1;
	++trees;
	return 0;
}

int Ccode_vcs::write_index_tree(std::string &oid, size_t &files)
{
	code_vcs_tree_node root;
	size_t trees = 0;

	files = 0;
	if (this->build_index_tree(root, files) != 0) return 1;
	return this->write_tree_node(root, trees, oid);
}

//write the tree objects of an arbitrary flat file map (used by merge, which never
//touches .code/index before the merge is known to be clean)
int Ccode_vcs::write_files_tree(const std::map<std::string, std::string> &files,
	std::string &oid, size_t &count)
{
	code_vcs_tree_node root;
	size_t trees = 0;

	oid.clear();
	count = 0;
	if (this->build_files_tree(files, root, count) != 0) return 1;
	return this->write_tree_node(root, trees, oid);
}

int Ccode_vcs::cmd_write_tree(std::vector<std::string> &args)
{
	std::string oid;
	size_t files = 0;

	if (args.size() != 1)
	{
		code_vcs_error("usage: write-tree");		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->write_index_tree(oid, files) != 0) return 1;
	printf("vcs_write_tree=ok tree=%s entries=%llu\n", oid.c_str(),
		(unsigned long long)files);
	return 0;
}

int Ccode_vcs::read_ident(const std::string &author_arg, const std::string &date_arg,
	code_vcs_ident &ident)
{
	const char *env;

	ident.name = "iwant";
	ident.email = "iwant@localhost";
	ident.date = 1700000000;
	ident.tz = "+0800";
	env = getenv("VCS_AUTHOR_NAME");
	if (env && env[0]) ident.name = env;
	env = getenv("VCS_AUTHOR_EMAIL");
	if (env && env[0]) ident.email = env;
	env = getenv("VCS_AUTHOR_DATE");
	if (env && env[0])
	{
		if (!code_vcs_parse_date_text(env, ident.date, ident.tz))
		{
			code_vcs_error("invalid VCS_AUTHOR_DATE: " + std::string(env));
			return 1;
		}
	}
	if (!author_arg.empty())
	{
		std::string name;
		std::string email;

		if (!code_vcs_parse_author_arg(author_arg, name, email))
		{
			code_vcs_error("invalid --author: " + author_arg);
			return 1;
		}
		ident.name = name;
		if (!email.empty()) ident.email = email;
	}
	if (!date_arg.empty())
	{
		if (!code_vcs_parse_date_text(date_arg, ident.date, ident.tz))
		{
			code_vcs_error("invalid --date: " + date_arg);
			return 1;
		}
	}
	if (!code_vcs_is_valid_ident_text(ident.name) || !code_vcs_is_valid_ident_text(ident.email) ||
		ident.email.find(' ') != std::string::npos)
	{
		code_vcs_error("invalid commit identity");
		return 1;
	}
	return 0;
}

int Ccode_vcs::build_commit_payload(const std::string &tree,
	const std::vector<std::string> &parents, const code_vcs_ident &ident,
	const std::string &message, std::vector<unsigned char> &payload)
{
	std::string text;
	std::string ident_text = code_vcs_ident_text(ident);
	size_t i;

	payload.clear();
	if (!code_vcs_is_sha(tree))
	{
		code_vcs_error("invalid tree object name: " + tree);
		return 1;
	}
	text = "tree " + tree + "\n";
	for (i = 0; i < parents.size(); ++i)
	{
		if (!code_vcs_is_sha(parents[i]))
		{
			code_vcs_error("invalid parent object name: " + parents[i]);
			return 1;
		}
		text += "parent " + parents[i] + "\n";
	}
	text += "author " + ident_text + "\n";
	text += "committer " + ident_text + "\n";
	text += "\n";
	payload.assign(text.begin(), text.end());
	payload.insert(payload.end(), message.begin(), message.end());
	if (!message.empty()) payload.push_back((unsigned char)'\n');
	return 0;
}

int Ccode_vcs::parse_commit(const std::string &oid, const std::vector<unsigned char> &payload,
	code_vcs_commit &commit)
{
	std::string text;
	size_t pos = 0;
	bool has_tree = false;
	bool has_author = false;
	size_t i;

	commit.oid = oid;
	commit.tree.clear();
	commit.parents.clear();
	commit.author_name.clear();
	commit.author_email.clear();
	commit.author_date = 0;
	commit.subject.clear();
	if (!payload.empty()) text.assign((const char *)&payload[0], payload.size());
	while (pos <= text.size())
	{
		size_t end = text.find('\n', pos);
		std::string line;

		if (end == std::string::npos)
		{
			line = text.substr(pos);
			pos = text.size() + 1;
		}
		else
		{
			line = text.substr(pos, end - pos);
			pos = end + 1;
		}
		if (line.empty())
		{
			commit.subject = code_vcs_first_line(text.substr(pos));
			break;
		}
		if (line.compare(0, 5, "tree ") == 0)
		{
			commit.tree = line.substr(5);
			has_tree = true;
		}
		else if (line.compare(0, 7, "parent ") == 0)
		{
			commit.parents.push_back(line.substr(7));
		}
		else if (line.compare(0, 7, "author ") == 0)
		{
			std::string tz;

			if (!code_vcs_parse_ident_line(line.substr(7), commit.author_name,
				commit.author_email, commit.author_date, tz))
			{
				code_vcs_error("corrupt commit object: " + oid);
				return 1;
			}
			has_author = true;
		}
		//committer and unknown headers (e.g. gpgsig continuation lines) are ignored by log
	}
	if (!has_tree || !code_vcs_is_sha(commit.tree) || !has_author)
	{
		code_vcs_error("corrupt commit object: " + oid);
		return 1;
	}
	for (i = 0; i < commit.parents.size(); ++i)
	{
		if (!code_vcs_is_sha(commit.parents[i]))
		{
			code_vcs_error("corrupt commit object: " + oid);
			return 1;
		}
	}
	return 0;
}

int Ccode_vcs::cmd_commit(std::vector<std::string> &args)
{
	std::string message;
	std::string author_arg;
	std::string date_arg;
	std::string head_ref;
	std::string old_sha;
	std::string tree_oid;
	std::string commit_oid;
	std::vector<std::string> parents;
	code_vcs_ident ident;
	std::vector<unsigned char> payload;
	size_t files = 0;
	bool have_message = false;
	bool stage_all = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-m" || a == "--message")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			message = args[++i];
			have_message = true;
		}
		else if (a == "-a" || a == "--all")
		{
			stage_all = true;
		}
		else if (a == "--author")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			author_arg = args[++i];
		}
		else if (a == "--date")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			date_arg = args[++i];
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else
		{
			code_vcs_error(CODE_VCS_COMMIT_USAGE);
			return 1;
		}
	}
	if (!have_message)
	{
		code_vcs_error(CODE_VCS_COMMIT_USAGE);
		return 1;
	}
	if (message.size() > CODE_VCS_MAX_MESSAGE)
	{
		code_vcs_error("commit message too long (max 1 MiB)");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->read_head(head_ref, old_sha) < 0) return 1;
	if (stage_all)
	{
		std::map<std::string, std::string> index;
		std::map<std::string, std::string> changes;
		std::map<std::string, std::string>::const_iterator it;

		if (this->load_index(index) != 0) return 1;
		if (this->walk_add(this->repo_root, "", 0, changes) != 0) return 1;
		if (!changes.empty())
		{
			for (it = changes.begin(); it != changes.end(); ++it) index[it->first] = it->second;
			if (this->save_index(index) != 0) return 1;
		}
	}
	if (this->read_ident(author_arg, date_arg, ident) != 0) return 1;
	code_vcs_strip_trailing_newlines(message);
	if (this->write_index_tree(tree_oid, files) != 0) return 1;
	if (!old_sha.empty())
	{
		std::string parent_type;
		std::vector<unsigned char> parent_payload;

		if (this->read_object_any(old_sha, parent_type, parent_payload) != 0) return 1;
		if (parent_type != "commit")
		{
			code_vcs_error("HEAD is not a commit: " + old_sha);
			return 1;
		}
		parents.push_back(old_sha);
	}
	if (this->build_commit_payload(tree_oid, parents, ident, message, payload) != 0) return 1;
	if (this->write_object("commit", payload, commit_oid) != 0) return 1;
	{
		std::string ident_line = code_vcs_ident_text(ident);
		std::string ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;

		if (this->update_ref_atomic(ref_name, commit_oid, old_sha, ident_line, message) != 0)
		{
			return 1;
		}
	}
	printf("vcs_commit=ok sha=%s tree=%s parent=%s\n", commit_oid.c_str(),
		tree_oid.c_str(), parents.empty() ? "none" : parents[0].c_str());
	return 0;
}

int Ccode_vcs::cmd_log(std::vector<std::string> &args)
{
	std::string sha;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;
	std::map<std::string, char> seen;
	unsigned int commits = 0;

	if (args.size() != 1)
	{
		code_vcs_error("usage: log");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->resolve_rev("HEAD", sha) != 0)
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	while (!sha.empty())
	{
		if (seen.find(sha) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + sha);
			return 1;
		}
		seen[sha] = 1;
		if (this->read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + sha);
			return 1;
		}
		if (this->parse_commit(sha, payload, commit) != 0) return 1;
		printf("vcs_log sha=%s tree=%s parents=%u author=%s <%s> date=%lld subject=%s\n",
			commit.oid.c_str(), commit.tree.c_str(),
			(unsigned int)commit.parents.size(), commit.author_name.c_str(),
			commit.author_email.c_str(), commit.author_date, commit.subject.c_str());
		++commits;
		if (commit.parents.empty()) break;
		sha = commit.parents[0];//linear history: only the first parent is walked
	}
	printf("vcs_log=ok commits=%u\n", commits);
	return 0;
}

int Ccode_vcs::read_blob_payload(const std::string &oid, std::vector<unsigned char> &payload)
{
	std::string type;

	payload.clear();
	if (this->read_object_any(oid, type, payload) != 0) return 1;
	if (type != "blob")
	{
		code_vcs_error("not a blob object: " + oid);
		return 1;
	}
	return 0;
}

//walk a tree object recursively and flatten it into rel path -> blob oid
int Ccode_vcs::flatten_tree(const std::string &tree_oid, const std::string &prefix,
	std::map<std::string, std::string> &files, int depth)
{
	std::string type;
	std::vector<unsigned char> payload;
	size_t pos = 0;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_error("tree too deep: " + tree_oid);
		return 1;
	}
	if (this->read_object_any(tree_oid, type, payload) != 0) return 1;
	if (type != "tree")
	{
		code_vcs_error("not a tree object: " + tree_oid);
		return 1;
	}
	while (pos < payload.size())
	{
		size_t sp = pos;
		size_t nul;
		std::string mode;
		std::string name;
		std::string child_oid;

		while (sp < payload.size() && payload[sp] != ' ') ++sp;
		if (sp >= payload.size() || sp == pos)
		{
			code_vcs_error("corrupt tree object: " + tree_oid);
			return 1;
		}
		mode.assign((const char *)&payload[pos], sp - pos);
		nul = sp + 1;
		while (nul < payload.size() && payload[nul] != 0) ++nul;
		if (nul >= payload.size() || nul == sp + 1)
		{
			code_vcs_error("corrupt tree object: " + tree_oid);
			return 1;
		}
		name.assign((const char *)&payload[sp + 1], nul - sp - 1);
		if (name == "." || name == ".." || name.find('/') != std::string::npos)
		{
			code_vcs_error("corrupt tree object: " + tree_oid);
			return 1;
		}
		if (nul + 33 > payload.size())
		{
			code_vcs_error("corrupt tree object: " + tree_oid);
			return 1;
		}
		child_oid = code_vcs_bytes_to_hex(&payload[nul + 1], 32);
		pos = nul + 33;
		if (mode == "40000")
		{
			if (this->flatten_tree(child_oid, prefix + name + "/", files, depth + 1) != 0) return 1;
		}
		else
		{
			files[prefix + name] = child_oid;
		}
	}
	return 0;
}

int Ccode_vcs::head_tree_files(std::map<std::string, std::string> &files)
{
	std::string ref_name;
	std::string sha;
	std::string type;
	code_vcs_commit commit;

	files.clear();
	if (this->read_head(ref_name, sha) < 0) return 1;
	if (sha.empty()) return 0;//unborn branch: HEAD has no tree yet
	{
		std::vector<unsigned char> payload;

		if (this->read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			//a hand-written ref may point at a blob (P106 smoke does this): treat as unborn
			code_vcs_warn("HEAD is not a commit, treated as unborn: " + sha);
			return 0;
		}
		if (this->parse_commit(sha, payload, commit) != 0) return 1;
	}
	return this->flatten_tree(commit.tree, "", files, 0);
}

//hash every work tree file (never .code, never symlinks): rel path -> blob sha;
//a file whose content can not be hashed stays present with an empty sha
int Ccode_vcs::walk_worktree(const std::string &dir, const std::string &rel, int depth,
	std::map<std::string, std::string> &files)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_warn("work tree too deep, skipped: " + dir);
		return 0;
	}
	if (code_vcs_list_dir(dir, names, is_dir) != 0)
	{
		if (depth == 0)
		{
			code_vcs_error("can not open work tree: " + dir);
			return 1;
		}
		code_vcs_warn("can not open directory: " + dir);
		return 0;
	}
	for (i = 0; i < names.size(); ++i)
	{
		std::string child_rel = rel.empty() ? names[i] : rel + "/" + names[i];
		std::string full = code_vcs_join(dir, names[i]);
		std::vector<std::string> parts;
		std::string sha;
		int ret;

		if (depth == 0 && names[i] == ".code") continue;//never walk the repository itself
		if (full.size() > CODE_VCS_MAX_PATH)
		{
			code_vcs_warn("path too long, skipped: " + full);
			continue;
		}
		if (is_dir[i])
		{
			if (this->walk_worktree(full, child_rel, depth + 1, files) != 0) return 1;
			continue;
		}
		if (!code_vcs_path_split(child_rel, parts))
		{
			code_vcs_warn("invalid path, skipped: " + child_rel);
			continue;
		}
		ret = this->hash_file_blob(full, sha);
		if (ret != 0)
		{
			if (ret == 1) code_vcs_warn("file too large, skipped: " + child_rel);
			else code_vcs_warn("can not read file: " + child_rel);
			files[child_rel] = std::string();//present but content unknown
			continue;
		}
		files[child_rel] = sha;
	}
	return 0;
}

//three-way status (HEAD commit tree vs .code/index vs work tree); output is one
//'vcs_status_line <XY> <path>' line per changed path, '_' marks an empty column:
//X = index vs HEAD: 'A' added, 'M' modified, 'D' deleted, '_' same;
//Y = work tree vs index: 'M' modified, 'D' deleted, '_' same;
//"??" untracked; deleted files keep the other column empty ("D_", "_D")
int Ccode_vcs::status_porcelain()
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> paths;
	unsigned int staged = 0;
	unsigned int unstaged = 0;
	unsigned int untracked = 0;
	size_t i;

	if (this->load_index(index) != 0) return 1;
	if (this->head_tree_files(head) != 0) return 1;
	if (this->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
	for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
	for (it = head.begin(); it != head.end(); ++it) paths.push_back(it->first);
	for (it = worktree.begin(); it != worktree.end(); ++it) paths.push_back(it->first);
	std::sort(paths.begin(), paths.end());
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	for (i = 0; i < paths.size(); ++i)
	{
		const std::string &path = paths[i];
		std::map<std::string, std::string>::const_iterator hi = head.find(path);
		std::map<std::string, std::string>::const_iterator ii = index.find(path);
		std::map<std::string, std::string>::const_iterator wi = worktree.find(path);
		bool in_head = hi != head.end();
		bool in_index = ii != index.end();
		bool in_work = wi != worktree.end();
		char x = '_';
		char y = '_';

		if (!in_head && !in_index)
		{
			printf("vcs_status_line ?? %s\n", path.c_str());
			++untracked;
			continue;
		}
		if (!in_head && in_index) x = 'A';
		else if (in_head && !in_index) x = 'D';
		else if (code_vcs_lower(hi->second) != code_vcs_lower(ii->second)) x = 'M';
		if (in_index)
		{
			if (!in_work) y = 'D';
			else if (!wi->second.empty() && code_vcs_lower(wi->second) != code_vcs_lower(ii->second)) y = 'M';
		}
		if (x == 'A' || x == 'M' || x == 'D') ++staged;
		if (y == 'M' || y == 'D') ++unstaged;
		if (x == '_' && y == '_') continue;//tracked and unchanged: nothing to report
		printf("vcs_status_line %c%c %s\n", x, y, path.c_str());
	}
	printf("vcs_status=ok staged=%u unstaged=%u untracked=%u\n", staged, unstaged, untracked);
	return 0;
}

int Ccode_vcs::walk_status(const std::string &dir, const std::string &rel, int depth,
	std::map<std::string, std::string> &index, std::map<std::string, std::string> &hits,
	int &untracked, int &modified)
{
	std::vector<std::string> names;
	std::vector<int> is_dir;
	size_t i;

	if (depth > CODE_VCS_MAX_DEPTH)
	{
		code_vcs_warn("work tree too deep, skipped: " + dir);
		return 0;
	}
	if (code_vcs_list_dir(dir, names, is_dir) != 0)
	{
		if (depth == 0)
		{
			code_vcs_error("can not open work tree: " + dir);
			return 1;
		}
		code_vcs_warn("can not open directory: " + dir);
		return 0;
	}
	for (i = 0; i < names.size(); ++i)
	{
		std::string child_rel = rel.empty() ? names[i] : rel + "/" + names[i];
		std::string full = code_vcs_join(dir, names[i]);

		if (depth == 0 && names[i] == ".code") continue;//never report the repository itself
		if (full.size() > CODE_VCS_MAX_PATH)
		{
			code_vcs_warn("path too long, skipped: " + full);
			continue;
		}
		if (is_dir[i])
		{
			if (this->walk_status(full, child_rel, depth + 1, index, hits, untracked, modified) != 0) return 1;
			continue;
		}
		{
			std::map<std::string, std::string>::const_iterator it = index.find(child_rel);
			if (it == index.end())
			{
				hits[child_rel] = "??";
				++untracked;
				continue;
			}
			{
				std::string sha;
				int ret = this->hash_file_blob(full, sha);
				if (ret == 1)
				{
					code_vcs_warn("file too large, skipped: " + child_rel);
					continue;
				}
				if (ret != 0)
				{
					code_vcs_warn("can not read file: " + child_rel);
					continue;
				}
				if (code_vcs_lower(it->second) != sha)
				{
					hits[child_rel] = "M";
					++modified;
				}
			}
		}
	}
	return 0;
}

int Ccode_vcs::cmd_status(std::vector<std::string> &args)
{
	int short_mode = 0;
	int porcelain = 0;
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> hits;
	std::map<std::string, std::string>::const_iterator it;
	int untracked = 0;
	int modified = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--short" || args[i] == "-s") short_mode = 1;
		else if (args[i] == "--porcelain") porcelain = 1;
		else
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (porcelain) return this->status_porcelain();//new three-way XY mode
	if (this->load_index(index) != 0) return 1;
	if (this->walk_status(this->repo_root, "", 0, index, hits, untracked, modified) != 0) return 1;
	if (!short_mode) printf("vcs_status=ok untracked=%d modified=%d\n", untracked, modified);
	for (it = hits.begin(); it != hits.end(); ++it)
	{
		printf("vcs_status_line %s %s\n", it->second.c_str(), it->first.c_str());
	}
	return 0;
}

//line diff: default compares work tree vs index, --cached compares index vs HEAD;
//output per changed text file: '--- a/<path>', '+++ b/<path>', '@@ ... @@', '-'/'+' lines;
//binary or oversized sides are skipped and counted; no changes => files=0 exit 0
int Ccode_vcs::cmd_diff(std::vector<std::string> &args)
{
	int cached = 0;
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	const std::map<std::string, std::string> *old_map = nullptr;
	const std::map<std::string, std::string> *new_map = nullptr;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> paths;
	std::string head_ref;
	std::string head_sha;
	unsigned long long added = 0;
	unsigned long long removed = 0;
	unsigned long long skipped = 0;
	unsigned int files = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--cached") cached = 1;
		else
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->load_index(index) != 0) return 1;
	if (this->read_head(head_ref, head_sha) < 0) return 1;
	if (!cached && head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (cached)
	{
		if (this->head_tree_files(head) != 0) return 1;
		old_map = &head;
		new_map = &index;
		for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
		for (it = head.begin(); it != head.end(); ++it) paths.push_back(it->first);
	}
	else
	{
		if (this->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
		old_map = &index;
		new_map = &worktree;
		for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
	}
	std::sort(paths.begin(), paths.end());
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	for (i = 0; i < paths.size(); ++i)
	{
		const std::string &path = paths[i];
		std::map<std::string, std::string>::const_iterator oi = old_map->find(path);
		std::map<std::string, std::string>::const_iterator ni = new_map->find(path);
		bool in_old = oi != old_map->end();
		bool in_new = ni != new_map->end();
		std::vector<unsigned char> old_payload;
		std::vector<unsigned char> new_payload;

		if (in_old && in_new &&
			code_vcs_lower(oi->second) == code_vcs_lower(ni->second)) continue;
		if (!cached && in_new && ni->second.empty())
		{
			code_vcs_warn("file content unknown, skipped: " + path);
			++skipped;
			continue;
		}
		if (in_old)
		{
			if (this->read_blob_payload(code_vcs_lower(oi->second), old_payload) != 0) return 1;
		}
		if (in_new)
		{
			if (cached)
			{
				if (this->read_blob_payload(code_vcs_lower(ni->second), new_payload) != 0) return 1;
			}
			else
			{
				int ret = this->read_file(code_vcs_native_path(this->repo_root, path),
					new_payload, CODE_VCS_DIFF_MAX);

				if (ret == 1)
				{
					++skipped;
					continue;
				}
				if (ret != 0)
				{
					code_vcs_error("can not read file: " + path);
					return 1;
				}
			}
		}
		if (code_vcs_emit_diff(path, old_payload, new_payload, added, removed, skipped) == 0)
		{
			++files;
		}
	}
	printf("vcs_diff=ok files=%u added=%llu removed=%llu skipped=%llu\n", files, added, removed, skipped);
	return 0;
}

//first-parent history from HEAD: one 'vcs_rev_list_line <oid>' per commit; --max-count N caps it
int Ccode_vcs::cmd_rev_list(std::vector<std::string> &args)
{
	long long max_count = -1;
	size_t i;
	std::string sha;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;
	std::map<std::string, char> seen;
	unsigned long long commits = 0;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--max-count")
		{
			std::string value;

			if (i + 1 >= args.size())
			{
				code_vcs_error("usage: rev-list [--max-count N]");
				return 1;
			}
			value = args[++i];
			if (!code_vcs_parse_count(value, max_count))
			{
				code_vcs_error("invalid --max-count: " + value);
				return 1;
			}
		}
		else if (a.size() >= 12 && a.compare(0, 12, "--max-count=") == 0)
		{
			std::string value = a.substr(12);

			if (!code_vcs_parse_count(value, max_count))
			{
				code_vcs_error("invalid --max-count: " + value);
				return 1;
			}
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else
		{
			code_vcs_error("usage: rev-list [--max-count N]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->resolve_rev("HEAD", sha) != 0)
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	while (!sha.empty() && (max_count < 0 || commits < (unsigned long long)max_count))
	{
		if (seen.find(sha) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + sha);
			return 1;
		}
		seen[sha] = 1;
		if (this->read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + sha);
			return 1;
		}
		if (this->parse_commit(sha, payload, commit) != 0) return 1;
		printf("vcs_rev_list_line %s\n", sha.c_str());
		++commits;
		if (commit.parents.empty()) break;
		sha = commit.parents[0];//first parent only, same as log
	}
	printf("vcs_rev_list=ok commits=%llu\n", commits);
	return 0;
}

//vcs branch [<name> [<rev>]]: no name lists refs/heads (current branch gets a " *" suffix);
//a name creates refs/heads/<name> at <rev> (default HEAD) through ref lock file + rename
int Ccode_vcs::cmd_branch(std::vector<std::string> &args)
{
	std::string name;
	std::string rev;
	std::string ref_name;
	std::string oid;
	std::string head_ref;
	std::string head_sha;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		if (name.empty()) name = a;
		else if (rev.empty()) rev = a;
		else
		{
			code_vcs_error("usage: branch [<name> [<rev>]]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (name.empty())
	{
		std::map<std::string, std::string> refs;
		std::map<std::string, std::string>::const_iterator it;
		unsigned int branches = 0;

		if (this->read_head(head_ref, head_sha) < 0) return 1;
		if (this->list_refs("refs/heads", refs) != 0) return 1;
		for (it = refs.begin(); it != refs.end(); ++it)
		{
			std::string short_name = it->first.substr(strlen("refs/heads/"));
			const char *marker = (!head_ref.empty() && head_ref == it->first) ? " *" : "";

			printf("vcs_branch_line %s %s%s\n", short_name.c_str(), it->second.c_str(), marker);
			++branches;
		}
		printf("vcs_branch=ok branches=%u\n", branches);
		return 0;
	}
	if (!code_vcs_is_valid_short_ref_name("refs/heads/", name))
	{
		code_vcs_error("invalid branch name: " + name);
		return 1;
	}
	if (this->resolve_commit(rev, oid) != 0) return 1;
	ref_name = "refs/heads/" + name;
	if (this->ref_exists(ref_name))
	{
		code_vcs_error("branch already exists: " + name);
		return 1;
	}
	if (this->create_ref_locked(ref_name, oid) != 0) return 1;
	printf("vcs_branch=ok name=%s sha=%s\n", name.c_str(), oid.c_str());
	return 0;
}

//vcs tag [<name> [<rev>]] [-m <msg>]: no name lists refs/tags (annotated tags are peeled);
//-m writes a git-format "tag" object, otherwise the ref points at the commit directly
int Ccode_vcs::cmd_tag(std::vector<std::string> &args)
{
	std::string name;
	std::string rev;
	std::string message;
	std::string ref_name;
	std::string oid;
	bool have_message = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-m" || a == "--message")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
				return 1;
			}
			message = args[++i];
			have_message = true;
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else if (name.empty()) name = a;
		else if (rev.empty()) rev = a;
		else
		{
			code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (name.empty())
	{
		std::map<std::string, std::string> refs;
		std::map<std::string, std::string>::const_iterator it;
		unsigned int tags = 0;

		if (have_message)
		{
			code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
			return 1;
		}
		if (this->list_refs("refs/tags", refs) != 0) return 1;
		for (it = refs.begin(); it != refs.end(); ++it)
		{
			std::string short_name = it->first.substr(strlen("refs/tags/"));
			std::string peeled;

			if (this->peel_tag(it->second, peeled) != 0)
			{
				code_vcs_error("can not peel tag: " + short_name);
				return 1;
			}
			printf("vcs_tag_line %s %s\n", short_name.c_str(), peeled.c_str());
			++tags;
		}
		printf("vcs_tag=ok tags=%u\n", tags);
		return 0;
	}
	if (!code_vcs_is_valid_short_ref_name("refs/tags/", name))
	{
		code_vcs_error("invalid tag name: " + name);
		return 1;
	}
	if (this->resolve_commit(rev, oid) != 0) return 1;
	ref_name = "refs/tags/" + name;
	if (this->ref_exists(ref_name))
	{
		code_vcs_error("tag already exists: " + name);
		return 1;
	}
	if (!have_message)
	{
		if (this->create_ref_locked(ref_name, oid) != 0) return 1;
		printf("vcs_tag=ok name=%s sha=%s\n", name.c_str(), oid.c_str());
		return 0;
	}
	{
		std::string tag_oid;
		std::string text;
		std::string ident_text;
		std::vector<unsigned char> payload;
		code_vcs_ident ident;

		if (message.size() > CODE_VCS_MAX_MESSAGE)
		{
			code_vcs_error("tag message too long (max 1 MiB)");
			return 1;
		}
		code_vcs_strip_trailing_newlines(message);
		if (this->read_ident("", "", ident) != 0) return 1;
		ident_text = code_vcs_ident_text(ident);
		//git tag object payload: object/type/tag/tagger headers, blank line, message + '\n'
		//(an empty message ends at the blank line, which is what git writes as well)
		text = "object " + oid + "\n" + "type commit\n" + "tag " + name + "\n" +
			"tagger " + ident_text + "\n" + "\n";
		payload.assign(text.begin(), text.end());
		if (!message.empty())
		{
			payload.insert(payload.end(), message.begin(), message.end());
			payload.push_back((unsigned char)'\n');
		}
		if (this->write_object("tag", payload, tag_oid) != 0) return 1;
		if (this->create_ref_locked(ref_name, tag_oid) != 0) return 1;
		printf("vcs_tag=ok name=%s sha=%s object=%s\n", name.c_str(), tag_oid.c_str(), oid.c_str());
	}
	return 0;
}

//turn the checkout target into a commit oid: 64 hex => detached oid; otherwise a branch name
//under refs/heads (full "refs/heads/<name>" is accepted too); missing/corrupt => unknown revision
int Ccode_vcs::resolve_checkout_target(const std::string &target, std::string &oid,
	std::string &branch, bool &detached)
{
	std::string ref_name;
	std::string text;

	oid.clear();
	branch.clear();
	detached = false;
	if (code_vcs_is_sha(target))
	{
		oid = code_vcs_lower(target);
		detached = true;
	}
	else
	{
		if (target.size() > strlen("refs/heads/") &&
			target.compare(0, strlen("refs/heads/"), "refs/heads/") == 0)
		{
			branch = target.substr(strlen("refs/heads/"));
		}
		else
		{
			branch = target;
		}
		ref_name = "refs/heads/" + branch;
		if (!code_vcs_is_valid_ref_name(ref_name) ||
			!code_vcs_file_exists(code_vcs_join(this->repo_dir, ref_name)))
		{
			code_vcs_error("unknown revision: " + target);
			return 1;
		}
		if (this->read_text(code_vcs_join(this->repo_dir, ref_name), text, CODE_VCS_MAX_REF) != 0)
		{
			code_vcs_error("unknown revision: " + target);
			return 1;
		}
		code_vcs_trim(text);
		if (!code_vcs_is_sha(text))
		{
			code_vcs_error("unknown revision: " + target);
			return 1;
		}
		oid = code_vcs_lower(text);
	}
	if (!code_vcs_file_exists(this->object_path(oid)))
	{
		code_vcs_error("unknown revision: " + target);
		return 1;
	}
	return 0;
}

//a checkout must never lose local work: staged changes (HEAD tree vs index), unstaged changes
//(index vs work tree) and untracked files that the target tree would overwrite are all dirty
int Ccode_vcs::checkout_dirty(const std::map<std::string, std::string> &target_files, bool &dirty)
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	std::map<std::string, std::string>::const_iterator it;

	dirty = false;
	if (this->load_index(index) != 0) return 1;
	if (this->head_tree_files(head) != 0) return 1;
	if (this->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
	for (it = index.begin(); it != index.end(); ++it)
	{
		std::map<std::string, std::string>::const_iterator hi;

		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		hi = head.find(it->first);
		if (hi == head.end() || code_vcs_lower(hi->second) != code_vcs_lower(it->second)) dirty = true;
	}
	for (it = head.begin(); it != head.end(); ++it)
	{
		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		if (index.find(it->first) == index.end()) dirty = true;
	}
	for (it = index.begin(); it != index.end(); ++it)
	{
		std::map<std::string, std::string>::const_iterator wi;

		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		wi = worktree.find(it->first);
		if (wi == worktree.end()) dirty = true;
		else if (wi->second.empty() || code_vcs_lower(wi->second) != code_vcs_lower(it->second)) dirty = true;
	}
	for (it = worktree.begin(); it != worktree.end(); ++it)
	{
		if (index.find(it->first) != index.end()) continue;
		if (head.find(it->first) != head.end()) continue;
		if (target_files.find(it->first) != target_files.end()) dirty = true;
	}
	return 0;
}

//write one work-tree file from a blob payload: same-directory temporary + atomic rename
int Ccode_vcs::write_worktree_file(const std::string &full, const std::vector<unsigned char> &payload)
{
	std::string parent;
	std::string tmp_path;
	FILE *fp = nullptr;

	if (full.empty() || full.size() > CODE_VCS_MAX_PATH)
	{
		code_vcs_error("work tree path too long: " + full);
		return 1;
	}
	parent = code_vcs_parent(full);
	if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
	{
		code_vcs_error("can not create work tree directory: " + parent);
		return 1;
	}
	if (code_vcs_open_temp(parent.empty() ? std::string(".") : parent,
		"code_vcs_checkout_", tmp_path, &fp) != 0)
	{
		code_vcs_error("can not create temporary file under: " + parent);
		return 1;
	}
	if (code_vcs_write_stream(fp, payload.empty() ? nullptr : &payload[0], payload.size()) != 0 ||
		code_vcs_sync_stream(fp) != 0)
	{
		code_vcs_error("can not write temporary file: " + tmp_path);
		fclose(fp);
		remove(tmp_path.c_str());
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close temporary file: " + tmp_path);
		remove(tmp_path.c_str());
		return 1;
	}
	if (code_vcs_rename_replace(tmp_path, full) != 0)
	{
		code_vcs_error("can not replace work tree file: " + full);
		remove(tmp_path.c_str());
		return 1;
	}
	return 0;
}

//materialize one flattened tree into the work tree (.code is never written), delete the
//tracked files that left the tree and rewrite .code/index; the caller updates HEAD/ref
//afterwards so a failed materialization leaves the old ref in place
int Ccode_vcs::materialize_files(const std::map<std::string, std::string> &old_files,
	const std::map<std::string, std::string> &target_files)
{
	std::map<std::string, std::string>::const_iterator it;

	for (it = target_files.begin(); it != target_files.end(); ++it)
	{
		std::vector<unsigned char> blob;
		std::string full = code_vcs_native_path(this->repo_root, it->first);

		if (this->read_blob_payload(it->second, blob) != 0) return 1;
		if (this->write_worktree_file(full, blob) != 0) return 1;
	}
	for (it = old_files.begin(); it != old_files.end(); ++it)
	{
		std::string full;

		if (target_files.find(it->first) != target_files.end()) continue;
		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		full = code_vcs_native_path(this->repo_root, it->first);
		if (!code_vcs_file_exists(full)) continue;
		if (remove(full.c_str()) != 0)
		{
			code_vcs_error("can not remove work tree file: " + it->first);
			return 1;
		}
	}
	return this->save_index(target_files);
}

//vcs checkout <branch|commit>: expand the target commit tree into the work tree (never .code),
//rewrite .code/index from that tree and switch HEAD atomically; local changes are refused
int Ccode_vcs::cmd_checkout(std::vector<std::string> &args)
{
	std::string target;
	std::string oid;
	std::string branch;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;
	std::map<std::string, std::string> target_files;
	std::map<std::string, std::string> old_files;
	bool detached = false;
	bool dirty = false;

	if (args.size() != 2 || args[1].empty() || args[1][0] == '-')
	{
		code_vcs_error("usage: checkout <branch|commit>");
		return 1;
	}
	target = args[1];
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->resolve_checkout_target(target, oid, branch, detached) != 0) return 1;
	if (this->read_object_any(oid, type, payload) != 0) return 1;
	if (type != "commit")
	{
		code_vcs_error("not a commit: " + oid);
		return 1;
	}
	if (this->parse_commit(oid, payload, commit) != 0) return 1;
	if (this->flatten_tree(commit.tree, "", target_files, 0) != 0) return 1;
	if (code_vcs_filter_tree_files(target_files) != 0) return 1;
	if (this->checkout_dirty(target_files, dirty) != 0) return 1;
	if (dirty)
	{
		code_vcs_error("local changes would be overwritten");
		return 1;
	}
	if (this->head_tree_files(old_files) != 0) return 1;
	if (this->materialize_files(old_files, target_files) != 0) return 1;
	if (detached)
	{
		if (this->write_head_atomic(oid + "\n") != 0) return 1;
	}
	else
	{
		if (this->write_head_atomic("ref: refs/heads/" + branch + "\n") != 0) return 1;
	}
	printf("vcs_checkout=ok target=%s mode=%s files=%llu\n", target.c_str(),
		detached ? "detached" : "branch", (unsigned long long)target_files.size());
	return 0;
}

//read one commit object and flatten its tree into rel path -> blob oid
int Ccode_vcs::read_commit_files(const std::string &commit_oid,
	std::map<std::string, std::string> &files)
{
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;

	files.clear();
	if (this->read_object_any(commit_oid, type, payload) != 0) return 1;
	if (type != "commit")
	{
		code_vcs_error("not a commit: " + commit_oid);
		return 1;
	}
	if (this->parse_commit(commit_oid, payload, commit) != 0) return 1;
	return this->flatten_tree(commit.tree, "", files, 0);
}

//collect every commit reachable from commit_oid (BFS over all parents, self included)
int Ccode_vcs::collect_ancestors(const std::string &commit_oid,
	std::map<std::string, char> &ancestors)
{
	std::vector<std::string> queue;
	size_t head = 0;

	ancestors.clear();
	if (!code_vcs_is_sha(commit_oid))
	{
		code_vcs_error("invalid commit object name: " + commit_oid);
		return 1;
	}
	ancestors[commit_oid] = 1;
	queue.push_back(commit_oid);
	while (head < queue.size())
	{
		std::string current = queue[head++];
		std::string type;
		std::vector<unsigned char> payload;
		code_vcs_commit commit;
		size_t i;

		if (queue.size() > CODE_VCS_MERGE_MAX_WALK)
		{
			code_vcs_error("commit history too large to merge");
			return 1;
		}
		if (this->read_object_any(current, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + current);
			return 1;
		}
		if (this->parse_commit(current, payload, commit) != 0) return 1;
		for (i = 0; i < commit.parents.size(); ++i)
		{
			if (ancestors.find(commit.parents[i]) != ancestors.end()) continue;
			ancestors[commit.parents[i]] = 1;
			queue.push_back(commit.parents[i]);
		}
	}
	return 0;
}

//nearest common ancestor along the first-parent chain of ours: the first chain commit
//that is reachable from theirs. A chain walk yields one base, so the multiple-base case
//of criss-cross merges is not resolved here; unrelated histories return an empty base.
int Ccode_vcs::find_merge_base(const std::string &ours,
	const std::map<std::string, char> &theirs_ancestors, std::string &base)
{
	std::string current = ours;
	std::map<std::string, char> seen;
	int depth = 0;

	base.clear();
	while (!current.empty())
	{
		std::string type;
		std::vector<unsigned char> payload;
		code_vcs_commit commit;

		if (seen.find(current) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + current);
			return 1;
		}
		seen[current] = 1;
		if (theirs_ancestors.find(current) != theirs_ancestors.end())
		{
			base = current;
			return 0;
		}
		if (++depth > CODE_VCS_MERGE_MAX_WALK)
		{
			code_vcs_error("commit history too large to merge");
			return 1;
		}
		if (this->read_object_any(current, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + current);
			return 1;
		}
		if (this->parse_commit(current, payload, commit) != 0) return 1;
		if (commit.parents.empty()) break;
		current = commit.parents[0];
	}
	return 0;//empty base: the two histories are unrelated
}

//resolve one path of the three-way merge: file-level fast paths first, then a line merge
//of the three blob payloads; conflict is set (and no new blob written) when both sides
//changed the path differently. Returns 0 resolved/conflict, 1 fatal error.
int Ccode_vcs::merge_file_content(const std::string &base_oid, bool base_present,
	const std::string &ours_oid, bool ours_present,
	const std::string &theirs_oid, bool theirs_present,
	std::string &result_oid, bool &result_present, bool &conflict)
{
	std::string base = code_vcs_lower(base_oid);
	std::string ours = code_vcs_lower(ours_oid);
	std::string theirs = code_vcs_lower(theirs_oid);

	result_oid.clear();
	result_present = false;
	conflict = false;
	if (!base_present)
	{
		//added on one or both sides; equal content is a clean add of that content
		if (!ours_present)
		{
			result_present = theirs_present;
			result_oid = theirs;
			return 0;
		}
		if (!theirs_present)
		{
			result_present = true;
			result_oid = ours;
			return 0;
		}
		if (ours == theirs)
		{
			result_present = true;
			result_oid = ours;
			return 0;
		}
		conflict = true;//both added with different content: no base to merge against
		return 0;
	}
	if (!ours_present && !theirs_present) return 0;//both deleted the path
	if (!ours_present)
	{
		if (base == theirs) return 0;//only ours deleted: keep the deletion
		conflict = true;//delete/modify conflict
		return 0;
	}
	if (!theirs_present)
	{
		if (base == ours) return 0;//only theirs deleted: keep the deletion
		conflict = true;//delete/modify conflict
		return 0;
	}
	if (ours == theirs)
	{
		result_present = true;
		result_oid = ours;
		return 0;
	}
	if (base == ours)
	{
		result_present = true;
		result_oid = theirs;
		return 0;
	}
	if (base == theirs)
	{
		result_present = true;
		result_oid = ours;
		return 0;
	}
	{
		std::vector<unsigned char> base_payload;
		std::vector<unsigned char> ours_payload;
		std::vector<unsigned char> theirs_payload;
		std::vector<unsigned char> merged;
		int ret;

		if (this->read_blob_payload(base, base_payload) != 0) return 1;
		if (this->read_blob_payload(ours, ours_payload) != 0) return 1;
		if (this->read_blob_payload(theirs, theirs_payload) != 0) return 1;
		ret = code_vcs_merge3(base_payload, ours_payload, theirs_payload, merged);
		if (ret < 0)
		{
			code_vcs_error("merged file too large (max 64 MiB)");
			return 1;
		}
		if (ret == 1)
		{
			conflict = true;
			return 0;
		}
		if (this->write_object("blob", merged, result_oid) != 0) return 1;
		result_present = true;
		return 0;
	}
}

//three-way merge of two flattened commit trees against their base; result_files holds
//the clean resolution and conflicts the paths either side changed differently
int Ccode_vcs::merge_files(const std::map<std::string, std::string> &base_files,
	const std::map<std::string, std::string> &ours_files,
	const std::map<std::string, std::string> &theirs_files,
	std::map<std::string, std::string> &result_files,
	std::vector<std::string> &conflicts)
{
	std::map<std::string, char> paths;
	std::map<std::string, char>::const_iterator pit;
	std::map<std::string, std::string>::const_iterator it;

	result_files.clear();
	conflicts.clear();
	for (it = base_files.begin(); it != base_files.end(); ++it) paths[it->first] = 1;
	for (it = ours_files.begin(); it != ours_files.end(); ++it) paths[it->first] = 1;
	for (it = theirs_files.begin(); it != theirs_files.end(); ++it) paths[it->first] = 1;
	for (pit = paths.begin(); pit != paths.end(); ++pit)
	{
		const std::string &path = pit->first;
		std::map<std::string, std::string>::const_iterator bit = base_files.find(path);
		std::map<std::string, std::string>::const_iterator oit = ours_files.find(path);
		std::map<std::string, std::string>::const_iterator tit = theirs_files.find(path);
		std::string result_oid;
		bool result_present = false;
		bool conflict = false;

		if (this->merge_file_content(
			bit == base_files.end() ? std::string() : bit->second, bit != base_files.end(),
			oit == ours_files.end() ? std::string() : oit->second, oit != ours_files.end(),
			tit == theirs_files.end() ? std::string() : tit->second, tit != theirs_files.end(),
			result_oid, result_present, conflict) != 0)
		{
			return 1;
		}
		if (conflict)
		{
			conflicts.push_back(path);
			continue;
		}
		if (result_present) result_files[path] = result_oid;
	}
	return 0;
}

//vcs merge <branch|oid> [--ff-only] [--no-ff] [-m <message>]:
//up-to-date when the target is already reachable from HEAD; fast-forward moves the
//current branch (or detached HEAD) over the target tree through the checkout kernel
//without a commit; otherwise a three-way merge against the merge base writes a
//two-parent commit (parents ours, theirs), materializes the work tree/index and moves
//the ref. A conflict writes no commit and no ref: the work tree and .code/index keep
//ours (no conflict markers) and the command exits 1.
int Ccode_vcs::cmd_merge(std::vector<std::string> &args)
{
	std::string target;
	std::string message;
	std::string target_oid;
	std::string head_ref;
	std::string head_sha;
	std::string base_oid;
	std::string commit_oid;
	std::string tree_oid;
	std::string ident_line;
	std::string ref_name;
	std::map<std::string, std::string> base_files;
	std::map<std::string, std::string> ours_files;
	std::map<std::string, std::string> theirs_files;
	std::map<std::string, std::string> result_files;
	std::map<std::string, std::string> old_files;
	std::map<std::string, char> ours_ancestors;
	std::map<std::string, char> theirs_ancestors;
	std::vector<std::string> conflicts;
	std::vector<std::string> parents;
	std::vector<unsigned char> payload;
	code_vcs_ident ident;
	bool have_message = false;
	bool ff_only = false;
	bool no_ff = false;
	bool target_is_ancestor;
	bool head_is_ancestor;
	bool fast_forward;
	bool dirty = false;
	size_t files = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--ff-only") ff_only = true;
		else if (a == "--no-ff") no_ff = true;
		else if (a == "-m" || a == "--message")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_MERGE_USAGE);
				return 1;
			}
			message = args[++i];
			have_message = true;
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else if (target.empty()) target = a;
		else
		{
			code_vcs_error(CODE_VCS_MERGE_USAGE);
			return 1;
		}
	}
	if (target.empty())
	{
		code_vcs_error(CODE_VCS_MERGE_USAGE);
		return 1;
	}
	if (ff_only && no_ff)
	{
		code_vcs_error("options --ff-only and --no-ff are mutually exclusive");
		return 1;
	}
	if (message.size() > CODE_VCS_MAX_MESSAGE)
	{
		code_vcs_error("merge message too long (max 1 MiB)");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->read_head(head_ref, head_sha) < 0) return 1;
	if (head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (this->resolve_commit(target, target_oid) != 0) return 1;
	if (this->collect_ancestors(head_sha, ours_ancestors) != 0) return 1;
	if (this->collect_ancestors(target_oid, theirs_ancestors) != 0) return 1;
	target_is_ancestor = ours_ancestors.find(target_oid) != ours_ancestors.end();
	head_is_ancestor = theirs_ancestors.find(head_sha) != theirs_ancestors.end();
	if (target_oid == head_sha || target_is_ancestor)
	{
		printf("vcs_merge=ok type=up-to-date\n");//no operation: already merged into HEAD
		return 0;
	}
	if (ff_only && !head_is_ancestor)
	{
		code_vcs_error("not possible to fast-forward");
		return 1;
	}
	if (this->read_commit_files(head_sha, ours_files) != 0) return 1;
	if (this->read_commit_files(target_oid, theirs_files) != 0) return 1;
	fast_forward = head_is_ancestor && !no_ff;
	if (fast_forward)
	{
		result_files = theirs_files;
	}
	else
	{
		if (this->find_merge_base(head_sha, theirs_ancestors, base_oid) != 0) return 1;
		if (base_oid.empty())
		{
			code_vcs_error("refusing to merge unrelated histories");
			return 1;
		}
		if (this->read_commit_files(base_oid, base_files) != 0) return 1;
		if (this->merge_files(base_files, ours_files, theirs_files, result_files, conflicts) != 0)
		{
			return 1;
		}
		if (!conflicts.empty())
		{
			for (i = 0; i < conflicts.size(); ++i)
			{
				printf("vcs_merge_conflict %s\n", conflicts[i].c_str());
			}
			printf("vcs_merge=failed conflicts=%u\n", (unsigned int)conflicts.size());
			return 1;
		}
	}
	if (code_vcs_filter_tree_files(result_files) != 0) return 1;
	if (this->checkout_dirty(result_files, dirty) != 0) return 1;
	if (dirty)
	{
		code_vcs_error("local changes would be overwritten");
		return 1;
	}
	if (this->read_ident("", "", ident) != 0) return 1;
	ident_line = code_vcs_ident_text(ident);
	if (!fast_forward)
	{
		if (this->write_files_tree(result_files, tree_oid, files) != 0) return 1;
		if (!have_message) message = code_vcs_merge_message(target, target_oid);
		code_vcs_strip_trailing_newlines(message);
		parents.push_back(head_sha);
		parents.push_back(target_oid);
		if (this->build_commit_payload(tree_oid, parents, ident, message, payload) != 0) return 1;
		if (this->write_object("commit", payload, commit_oid) != 0) return 1;
	}
	old_files = ours_files;
	if (this->materialize_files(old_files, result_files) != 0) return 1;
	ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;
	if (this->update_ref_atomic(ref_name, fast_forward ? target_oid : commit_oid, head_sha,
		ident_line, fast_forward ? ("merge " + target + ": Fast-forward") : message) != 0)
	{
		return 1;
	}
	if (fast_forward)
	{
		printf("vcs_merge=ok type=fast-forward from=%s to=%s files=%u\n",
			head_sha.c_str(), target_oid.c_str(), (unsigned int)result_files.size());
	}
	else
	{
		printf("vcs_merge=ok type=merge from=%s to=%s commit=%s files=%u\n",
			head_sha.c_str(), target_oid.c_str(), commit_oid.c_str(),
			(unsigned int)result_files.size());
	}
	return 0;
}

#ifndef CODE_VCS_TEST
#define CODE_VCS_TEST 0//1
#endif

#if CODE_VCS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
