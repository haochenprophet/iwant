#include "code_vcs.h"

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

#define CODE_VCS_MAX_FILE ((size_t)(64*1024*1024))//Round 1 single file limit
#define CODE_VCS_MAX_PATH 4096
#define CODE_VCS_MAX_DEPTH 128
#define CODE_VCS_MAX_HEADER 64
#define CODE_VCS_MAX_REF 4096
#define CODE_VCS_HEAD_DEFAULT "ref: refs/heads/master\n"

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

int Ccode_vcs::build_blob(const std::vector<unsigned char> &payload, std::vector<unsigned char> &blob)
{
	char header[CODE_VCS_MAX_HEADER];
	int n;
	size_t size;

	n = snprintf(header, sizeof(header), "blob %llu", (unsigned long long)payload.size());
	if (n < 0 || (size_t)n >= sizeof(header)) return -1;
	size = (size_t)n + 1;
	blob.clear();
	blob.reserve(size + payload.size());
	blob.insert(blob.end(), header, header + n);
	blob.push_back((unsigned char)0);
	blob.insert(blob.end(), payload.begin(), payload.end());
	return 0;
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
		else if (sha.empty()) sha = args[i];
		else
		{
			code_vcs_error("usage: cat-file -t|-p <sha>");
			return 1;
		}
	}
	if (!mode || sha.empty())
	{
		code_vcs_error("usage: cat-file -t|-p <sha>");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	sha = code_vcs_lower(sha);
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
		return -1;//only refs/... and short head names are supported in Round 1
	}
	if (this->read_text(ref_path, text, CODE_VCS_MAX_REF) != 0) return -1;
	code_vcs_trim(text);
	if (!code_vcs_is_sha(text)) return -1;
	sha = code_vcs_lower(text);
	return 0;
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
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> hits;
	std::map<std::string, std::string>::const_iterator it;
	int untracked = 0;
	int modified = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--short" || args[i] == "-s") short_mode = 1;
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
	if (this->walk_status(this->repo_root, "", 0, index, hits, untracked, modified) != 0) return 1;
	if (!short_mode) printf("vcs_status=ok untracked=%d modified=%d\n", untracked, modified);
	for (it = hits.begin(); it != hits.end(); ++it)
	{
		printf("vcs_status_line %s %s\n", it->second.c_str(), it->first.c_str());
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
