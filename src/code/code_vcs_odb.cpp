#include "code_vcs_odb.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file/fileHash.h"
#include "code_vcs_pack.h"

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

#if WINDOWS_OS
static const char code_vcs_sep = '\\';
#else
static const char code_vcs_sep = '/';
#endif

namespace n_code_vcs {

bool code_vcs_is_sep(char c)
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

std::string code_vcs_normalize(const std::string &path)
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

bool code_vcs_is_abs(const std::string &path)
{
#if WINDOWS_OS
	if (path.size() >= 2 && isalpha((unsigned char)path[0]) && path[1] == ':') return true;
	if (!path.empty() && code_vcs_is_sep(path[0])) return true;
	return false;
#else
	return !path.empty() && path[0] == '/';
#endif
}

std::string code_vcs_join(const std::string &a, const std::string &b)
{
	if (a.empty()) return b;
	if (b.empty()) return a;
	if (code_vcs_is_sep(a[a.size() - 1])) return a + b;
	return a + code_vcs_sep + b;
}

std::string code_vcs_native_path(const std::string &root, const std::string &rel)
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

std::string code_vcs_parent(const std::string &path)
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

std::string code_vcs_get_cwd()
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

bool code_vcs_dir_exists(const std::string &path)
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

bool code_vcs_file_exists(const std::string &path)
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

bool code_vcs_link_exists(const std::string &path)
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

int code_vcs_make_dirs(const std::string &path)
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

void code_vcs_trim(std::string &s)
{
	size_t b = 0;
	size_t e = s.size();
	while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
	while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
	s = s.substr(b, e - b);
}

std::string code_vcs_lower(const std::string &s)
{
	std::string out = s;
	size_t i;
	for (i = 0; i < out.size(); ++i)
	{
		if (out[i] >= 'A' && out[i] <= 'Z') out[i] = (char)(out[i] - 'A' + 'a');
	}
	return out;
}

bool code_vcs_is_sha(const std::string &s)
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

bool code_vcs_parse_count(const std::string &s, long long &value)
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

void code_vcs_error(const std::string &msg)
{
	fprintf(stderr, "vcs_error: %s\n", msg.c_str());
}

void code_vcs_warn(const std::string &msg)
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

int code_vcs_write_stream(FILE *fp, const void *data, size_t size)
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

int code_vcs_write_file(const std::string &path, const void *data, size_t size)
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

int code_vcs_sync_stream(FILE *fp)
{
	if (fflush(fp) != 0) return -1;
#if WINDOWS_OS
	if (_commit(_fileno(fp)) != 0) return -1;
#else
	if (fsync(fileno(fp)) != 0) return -1;
#endif
	return 0;
}

int code_vcs_rename_replace(const std::string &from, const std::string &to)
{
#if WINDOWS_OS
	if (MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING) != 0) return 0;
	return -1;
#else
	return rename(from.c_str(), to.c_str());
#endif
}

int code_vcs_write_file_locked(const std::string &path, const std::string &data)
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

int code_vcs_open_temp(const std::string &dir, const char *prefix, std::string &path, FILE **out)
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

int code_vcs_parse_header(const std::vector<unsigned char> &blob, std::string &type,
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

int code_vcs_list_dir(const std::string &dir, std::vector<std::string> &names, std::vector<int> &is_dir)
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

bool code_vcs_hex_to_bytes(const std::string &hex, std::vector<unsigned char> &bytes)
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

std::string code_vcs_bytes_to_hex(const unsigned char *data, size_t size)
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

void code_vcs_split_lines(const std::vector<unsigned char> &data, std::vector<std::string> &lines)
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

bool code_vcs_payload_binary(const std::vector<unsigned char> &data)
{
	size_t limit = data.size() < CODE_VCS_BINARY_SCAN ? data.size() : CODE_VCS_BINARY_SCAN;
	size_t i;

	for (i = 0; i < limit; ++i)
	{
		if (data[i] == 0) return true;
	}
	return false;
}

void code_vcs_split_text_lines(const std::vector<unsigned char> &data,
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

std::string code_vcs_first_line(const std::string &text)
{
	size_t end = text.find('\n');
	std::string line = (end == std::string::npos) ? text : text.substr(0, end);

	if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
	return line;
}

void code_vcs_strip_trailing_newlines(std::string &text)
{
	while (!text.empty() && (text[text.size() - 1] == '\n' || text[text.size() - 1] == '\r'))
	{
		text.erase(text.size() - 1);
	}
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

bool code_vcs_parse_date_text(const std::string &text, long long &date, std::string &tz)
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

std::string code_vcs_ident_text(const code_vcs_ident &ident)
{
	char date[32];

	snprintf(date, sizeof(date), "%lld", ident.date);
	return ident.name + " <" + ident.email + "> " + date + " " + ident.tz;
}

bool code_vcs_is_valid_ident_text(const std::string &text)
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

bool code_vcs_parse_author_arg(const std::string &text, std::string &name,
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

Ccode_vcs_odb::Ccode_vcs_odb()
{
	this->my_init();
}

Ccode_vcs_odb::~Ccode_vcs_odb()
{
}

int Ccode_vcs_odb::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_odb";
	this->alias = "code_vcs_odb";
	this->repo_dir.clear();
	this->cwd.clear();
	return 0;
}

//object file path: <repo>/.code/objects/<sha[0:2]>/<sha[2:]> (no oid validation)
std::string Ccode_vcs_odb::object_path(const std::string &sha) const
{
	std::string dir = code_vcs_join(this->repo_dir, "objects");
	dir = code_vcs_join(dir, sha.substr(0, 2));
	return code_vcs_join(dir, sha.substr(2));
}

//true when the content-addressed object file exists (same name means same bytes); P121: a
//repository whose loose copies were pruned by "pack --prune" still has the object inside
//<repo>/.code/objects.pack, so the pack index is consulted as a second source
bool Ccode_vcs_odb::has_object(const std::string &sha) const
{
	if (!code_vcs_is_sha(sha)) return false;
	if (code_vcs_file_exists(this->object_path(sha))) return true;
	return code_vcs_pack_has_object(this->repo_dir, sha);
}

int Ccode_vcs_odb::read_file(const std::string &path, std::vector<unsigned char> &out, size_t max_size)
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

int Ccode_vcs_odb::read_text(const std::string &path, std::string &text, size_t max_size)
{
	std::vector<unsigned char> data;
	int ret;

	text.clear();
	ret = this->read_file(path, data, max_size);
	if (ret != 0) return ret;
	if (!data.empty()) text.assign((const char *)&data[0], data.size());
	return 0;
}

int Ccode_vcs_odb::build_object(const std::string &type, const std::vector<unsigned char> &payload,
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

int Ccode_vcs_odb::build_blob(const std::vector<unsigned char> &payload, std::vector<unsigned char> &blob)
{
	return this->build_object("blob", payload, blob);
}

int Ccode_vcs_odb::hash_blob(const std::vector<unsigned char> &blob, std::string &sha)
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

int Ccode_vcs_odb::hash_file_blob(const std::string &path, std::string &sha)
{
	std::vector<unsigned char> payload;
	std::vector<unsigned char> blob;
	int ret;

	ret = this->read_file(path, payload, CODE_VCS_MAX_FILE);
	if (ret != 0) return ret;
	if (this->build_blob(payload, blob) != 0) return -1;
	return this->hash_blob(blob, sha);
}

int Ccode_vcs_odb::write_object(const std::string &type, const std::vector<unsigned char> &payload,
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

int Ccode_vcs_odb::store_object(const std::string &sha, const std::vector<unsigned char> &blob)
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

int Ccode_vcs_odb::read_object(const std::string &sha, std::vector<unsigned char> &blob)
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
	if (ret == 0) return 0;
	//P121: the loose object file is missing, fall back to the self-developed pack container
	//(loose stays primary; a pack miss keeps the previous "object not found" behavior)
	if (code_vcs_pack_read_object(this->repo_dir, sha, blob) == 0) return 0;
	code_vcs_error("object not found: " + sha);
	return 1;
}

int Ccode_vcs_odb::read_object_any(const std::string &oid, std::string &type,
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

int Ccode_vcs_odb::parse_commit(const std::string &oid, const std::vector<unsigned char> &payload,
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

int Ccode_vcs_odb::read_blob_payload(const std::string &oid, std::vector<unsigned char> &payload)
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

int Ccode_vcs_odb::flatten_tree(const std::string &tree_oid, const std::string &prefix,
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

int Ccode_vcs_odb::read_commit_files(const std::string &commit_oid,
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

int Ccode_vcs_odb::build_commit_payload(const std::string &tree,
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

}

#ifndef CODE_VCS_ODB_TEST
#define CODE_VCS_ODB_TEST 0//1
#endif

#if CODE_VCS_ODB_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
