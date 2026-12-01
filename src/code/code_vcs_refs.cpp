#include "code_vcs_refs.h"

#include <stdio.h>
#include <string.h>

#if WINDOWS_OS
#include <windows.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#define CODE_VCS_ZERO_SHA \
	"0000000000000000" "0000000000000000" "0000000000000000" "0000000000000000"//64 hex zeros

namespace n_code_vcs {

std::string code_vcs_merge_message(const std::string &target, const std::string &oid)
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

bool code_vcs_is_valid_ref_name(const std::string &name)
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

bool code_vcs_is_valid_short_ref_name(const std::string &prefix, const std::string &name)
{
	if (name.empty() || name == "HEAD") return false;
	if (name.size() > CODE_VCS_MAX_REF - prefix.size() - 2) return false;
	return code_vcs_is_valid_ref_name(prefix + name);
}

//P129: true when `name` is one ref below `prefix` ("refs/heads" -> "refs/heads/<name>"),
//the same namespace rule Ccode_vcs_refs::list_refs has always used for loose refs
static bool code_vcs_refs_under_prefix(const std::string &name, const std::string &prefix)
{
	return name.size() > prefix.size() && name.compare(0, prefix.size(), prefix) == 0 &&
		name[prefix.size()] == '/';
}

//P129: remove one empty directory (0 removed, -1 kept because it is not empty or the call failed)
static int code_vcs_refs_remove_dir(const std::string &dir)
{
#if WINDOWS_OS
	if (RemoveDirectoryA(dir.c_str()) != 0) return 0;
#else
	if (rmdir(dir.c_str()) == 0) return 0;
#endif
	return -1;
}

//P129: drop the empty parent directories left behind by a pruned loose ref. The category
//directory (<repo>/.code/refs/heads or refs/tags) itself is never removed, like git's
//try_remove_empty_parents which keeps the two path components below "refs"
static void code_vcs_refs_remove_empty_parents(const std::string &path,
	const std::string &stop_dir)
{
	std::string dir = code_vcs_parent(path);
	size_t stop_len = stop_dir.size();

	while (!dir.empty() && dir.size() > stop_len && dir.compare(0, stop_len, stop_dir) == 0)
	{
		if (code_vcs_refs_remove_dir(dir) != 0) break;
		dir = code_vcs_parent(dir);
	}
}

//P129: write <repo>/.code/packed-refs through a same-directory exclusive temporary file,
//flush+sync it and rename it over the old file; every failure path removes the temporary
//file, so readers either see the old or the complete new packed file
static int code_vcs_refs_write_packed(const std::string &path, const std::string &text)
{
	std::string dir = code_vcs_parent(path);
	std::string tmp_path;
	FILE *fp = nullptr;

	if (code_vcs_open_temp(dir, "packed-refs.", tmp_path, &fp) != 0)
	{
		code_vcs_error("can not create a temporary packed-refs file under: " + dir);
		return 1;
	}
	if (code_vcs_write_stream(fp, text.data(), text.size()) != 0 ||
		code_vcs_sync_stream(fp) != 0)
	{
		code_vcs_error("can not write the temporary packed-refs file: " + tmp_path);
		fclose(fp);
		remove(tmp_path.c_str());
		return 1;
	}
	if (fclose(fp) != 0)
	{
		code_vcs_error("can not close the temporary packed-refs file: " + tmp_path);
		remove(tmp_path.c_str());
		return 1;
	}
	if (code_vcs_rename_replace(tmp_path, path) != 0)
	{
		code_vcs_error("can not rename the temporary packed-refs file to: " + path);
		remove(tmp_path.c_str());
		return 1;
	}
	return 0;
}

//P130: resolve the repository root argument of the shared readers to the .code directory: a
//work tree root that holds .code resolves to <root>/.code, a .code directory (or any other
//path, e.g. the located remote code dir) stays itself; an empty argument is an empty
//repository, so every read misses instead of touching a relative path of the process cwd
static std::string code_vcs_refs_code_dir(const std::string &repo_root)
{
	std::string nested;

	if (repo_root.empty()) return std::string();
	nested = code_vcs_join(repo_root, ".code");
	if (code_vcs_dir_exists(nested)) return nested;
	return repo_root;
}

//P130: bounded file read for the repository-path ref readers (a loose ref or packed-refs
//file); they must work without a Ccode_vcs_odb instance. 0 read, 1 not a regular file
//(missing), 2 larger than max_size, -1 unreadable.
static int code_vcs_refs_read_file(const std::string &path, std::string &text, size_t max_size)
{
	FILE *fp;
	char buf[4096];
	size_t n;

	text.clear();
	if (path.empty() || path.size() > CODE_VCS_MAX_PATH) return 1;
	fp = fopen(path.c_str(), "rb");
	if (!fp) return code_vcs_file_exists(path) ? -1 : 1;
	while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
	{
		if (text.size() + n > max_size)
		{
			fclose(fp);
			return 2;
		}
		text.append(buf, n);
	}
	if (ferror(fp) != 0)
	{
		fclose(fp);
		return -1;
	}
	if (fclose(fp) != 0) return -1;
	return 0;
}

//P130/P131: parse one packed-refs text (P129 format): blank lines and '#' comment/header
//lines, the "<64 hex oid> <ref>" entries and the "^<peeled oid>" line git writes after an
//annotated tag (peel values are validated and dropped, only ref -> oid is needed here); a
//malformed text is an error, because silently dropping a packed ref would change every
//revision lookup. The text based form lets the P131 delete reader validate and filter the
//same bytes once (read_packed_file reads the file and delegates here).
static int code_vcs_refs_parse_packed(const std::string &text, const std::string &path,
	std::map<std::string, std::string> &refs)
{
	std::string previous;
	size_t pos = 0;

	refs.clear();
	while (pos < text.size())
	{
		size_t end = text.find('\n', pos);
		size_t sp;
		std::string line;

		if (end == std::string::npos)
		{
			line = text.substr(pos);
			pos = text.size();
		}
		else
		{
			line = text.substr(pos, end - pos);
			pos = end + 1;
		}
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (line.empty() || line[0] == '#') continue;
		if (line[0] == '^')
		{
			if (previous.empty() || !code_vcs_is_sha(line.substr(1)))
			{
				code_vcs_error("invalid packed-refs peel line: " + path);
				return 1;
			}
			continue;
		}
		sp = line.find(' ');
		if (sp == std::string::npos || sp == 0 || sp + 1 >= line.size())
		{
			code_vcs_error("invalid packed-refs line: " + path);
			return 1;
		}
		{
			std::string sha = code_vcs_lower(line.substr(0, sp));
			std::string name = line.substr(sp + 1);

			if (!code_vcs_is_sha(sha))
			{
				code_vcs_error("invalid packed-refs object name: " + path);
				return 1;
			}
			if (!code_vcs_is_valid_ref_name(name))
			{
				code_vcs_error("invalid packed-refs ref name: " + name);
				return 1;
			}
			if (refs.find(name) != refs.end())
			{
				code_vcs_error("duplicate packed-refs ref: " + name);
				return 1;
			}
			refs[name] = sha;
			previous = name;
		}
	}
	return 0;
}

//P130: read one packed-refs file by path through the P129 parser: a missing file is an
//empty packed store (0, not an error), an unreadable or malformed one is an error.
static int code_vcs_refs_read_packed_file(const std::string &path,
	std::map<std::string, std::string> &refs)
{
	std::string text;
	int ret;

	refs.clear();
	if (!code_vcs_file_exists(path)) return 0;
	ret = code_vcs_refs_read_file(path, text, CODE_VCS_MAX_FILE);
	if (ret == 2)
	{
		code_vcs_error("packed-refs too large (max 64 MiB): " + path);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read packed-refs: " + path);
		return 1;
	}
	return code_vcs_refs_parse_packed(text, path, refs);
}

//P131: true when one raw packed-refs line (trailing CR/LF already stripped) is the entry of
//`ref_name`; the line format "<64 hex oid> <ref>" was validated by the parser before.
static bool code_vcs_refs_packed_entry_is(const std::string &line, const std::string &ref_name)
{
	size_t sp = line.find(' ');

	if (sp == std::string::npos || sp == 0) return false;
	return line.size() > sp + 1 && line.compare(sp + 1, std::string::npos, ref_name) == 0;
}

//P131: filter one ref out of a packed-refs text that code_vcs_refs_parse_packed accepted:
//drop its "<oid> <ref>" line and the "^<peeled>" line that follows it, keep every other
//byte (the sorted header, comment lines, the entries and peel lines of the other tags, the
//original line endings and a missing trailing newline). A '#' line between the entry and its
//peel line does not drop the entry's peel skip: the parser binds a peel line to the previous
//ref entry, not to the previous line. `removed` reports whether the ref was packed.
static void code_vcs_refs_filter_packed(const std::string &text, const std::string &ref_name,
	std::string &out, bool &removed)
{
	size_t pos = 0;
	bool skip_peel = false;

	removed = false;
	out.clear();
	out.reserve(text.size());
	while (pos < text.size())
	{
		size_t eol = text.find('\n', pos);
		size_t line_end = (eol == std::string::npos) ? text.size() : eol + 1;
		std::string line = text.substr(pos, line_end - pos);
		std::string core = line;

		while (!core.empty() && (core[core.size() - 1] == '\n' || core[core.size() - 1] == '\r'))
		{
			core.erase(core.size() - 1);
		}
		pos = line_end;
		if (core.empty() || core[0] == '#')
		{
			out += line;//header/comment/blank line: kept, the pending peel skip stays
			continue;
		}
		if (core[0] == '^')
		{
			if (skip_peel)
			{
				removed = true;
				skip_peel = false;
			}
			else
			{
				out += line;
			}
			continue;
		}
		if (code_vcs_refs_packed_entry_is(core, ref_name))
		{
			removed = true;
			skip_peel = true;
			continue;
		}
		skip_peel = false;
		out += line;
	}
}

//P131: the ref namespace directory of a ref ("refs/heads/<name>" -> "refs/heads"); the
//empty-directory cleanup stops there, so deleting a branch never removes .code/refs/heads
static std::string code_vcs_refs_category(const std::string &ref_name)
{
	size_t first = ref_name.find('/');
	size_t second = (first == std::string::npos) ? std::string::npos : ref_name.find('/', first + 1);

	if (second == std::string::npos) return "refs";
	return ref_name.substr(0, second);
}

//P130: recursive walk of the loose ref files below `dir` (same rules as the former
//Ccode_vcs_refs::walk_refs: depth capped, .lock skipped, invalid/ill-formed entries warn and
//are skipped). `prefix` is the ref namespace the directory maps to ("refs/heads").
static int code_vcs_refs_walk(const std::string &dir, const std::string &prefix,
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
			if (code_vcs_refs_walk(full, ref_name, refs, depth + 1) != 0) return 1;
			continue;
		}
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			code_vcs_warn("invalid ref name, skipped: " + ref_name);
			continue;
		}
		if (code_vcs_refs_read_file(full, text, CODE_VCS_MAX_REF) != 0)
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

//P130: one ref of an arbitrary repository, loose first then <code>/packed-refs. Missing
//ref = found=false (return 0); unreadable/malformed loose or packed store = 1 (errors are
//reported here, callers must fail closed: a ref value they can not read must not be
//treated as "no old value").
int code_vcs_read_repo_ref(const std::string &repo_root, const std::string &ref_name,
	std::string &sha, bool &found)
{
	std::string code_dir;
	std::string path;
	std::string text;
	std::map<std::string, std::string> packed;
	std::map<std::string, std::string>::const_iterator it;
	int ret;

	sha.clear();
	found = false;
	if (!code_vcs_is_valid_ref_name(ref_name))
	{
		code_vcs_error("invalid ref name: " + ref_name);
		return 1;
	}
	code_dir = code_vcs_refs_code_dir(repo_root);
	if (code_dir.empty()) return 0;
	path = code_vcs_join(code_dir, ref_name);
	ret = code_vcs_refs_read_file(path, text, CODE_VCS_MAX_REF);
	if (ret == 0)
	{
		code_vcs_trim(text);
		if (!code_vcs_is_sha(text))
		{
			code_vcs_error("invalid ref value: " + ref_name);
			return 1;
		}
		sha = code_vcs_lower(text);
		found = true;
		return 0;
	}
	if (ret != 1)
	{
		code_vcs_error("can not read ref: " + ref_name);
		return 1;
	}
	if (code_vcs_refs_read_packed_file(code_vcs_join(code_dir, "packed-refs"), packed) != 0)
	{
		return 1;
	}
	it = packed.find(ref_name);
	if (it == packed.end()) return 0;
	sha = it->second;
	found = true;
	return 0;
}

//P130: every ref below `prefix` of an arbitrary repository: the loose tree union the packed
//file, a loose ref overrides the packed entry with the same name, result byte sorted. A
//missing loose directory is not an error (it is the normal state after pack-refs --prune).
int code_vcs_list_repo_refs(const std::string &repo_root, const std::string &prefix,
	std::map<std::string, std::string> &refs)
{
	std::string code_dir = code_vcs_refs_code_dir(repo_root);
	std::string dir;
	std::map<std::string, std::string> packed;
	std::map<std::string, std::string>::const_iterator it;

	refs.clear();
	if (code_dir.empty()) return 0;
	dir = code_vcs_join(code_dir, prefix);
	if (code_vcs_dir_exists(dir))
	{
		if (code_vcs_refs_walk(dir, prefix, refs, 0) != 0) return 1;
	}
	if (code_vcs_refs_read_packed_file(code_vcs_join(code_dir, "packed-refs"), packed) != 0)
	{
		return 1;
	}
	for (it = packed.begin(); it != packed.end(); ++it)
	{
		if (!code_vcs_refs_under_prefix(it->first, prefix)) continue;
		if (refs.find(it->first) != refs.end()) continue;
		refs[it->first] = it->second;
	}
	return 0;
}

Ccode_vcs_refs::Ccode_vcs_refs()
{
	this->my_init();
}

Ccode_vcs_refs::~Ccode_vcs_refs()
{
}

int Ccode_vcs_refs::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_refs";
	this->alias = "code_vcs_refs";
	this->repo_dir.clear();
	this->odb = nullptr;
	return 0;
}

//path of a repository ref/HEAD: the name is stored directly under <repo>/.code
std::string Ccode_vcs_refs::ref_path(const std::string &ref_name) const
{
	return code_vcs_join(this->repo_dir, ref_name);
}

//P129/P130: the class read side of the packed file, delegating to the shared parser so the
//local layer and the remote protocol use byte-identical packed-refs rules. A missing file
//is an empty packed store; an unreadable or malformed one is an error.
int Ccode_vcs_refs::read_packed_refs(std::map<std::string, std::string> &refs)
{
	refs.clear();
	if (this->repo_dir.empty()) return 0;
	return code_vcs_refs_read_packed_file(code_vcs_join(this->repo_dir, "packed-refs"), refs);
}

//P129/P130: resolve one full ref name through the shared merge reader: the loose ref file
//shadows the packed-refs entry with the same name (git precedence), so a ref update always
//wins over the packed value. A ref that is neither loose nor packed is "not found"
//(found=false, return 0), not an error.
int Ccode_vcs_refs::read_ref_value(const std::string &ref_name, std::string &sha, bool &found)
{
	return code_vcs_read_repo_ref(this->repo_dir, ref_name, sha, found);
}

int Ccode_vcs_refs::resolve_rev(const std::string &rev, std::string &sha)
{
	std::string ref;
	std::string text;
	bool found = false;

	if (rev.empty()) return -1;
	if (rev == "HEAD")
	{
		if (this->odb->read_text(this->ref_path("HEAD"), text, CODE_VCS_MAX_REF) != 0) return -1;
		code_vcs_trim(text);
		if (text.size() >= 4 && text.compare(0, 4, "ref:") == 0)
		{
			ref = text.substr(4);
			code_vcs_trim(ref);
			if (ref.size() <= 5 || ref.compare(0, 5, "refs/") != 0) return -1;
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
		ref = rev;
	}
	else if (rev.find('/') == std::string::npos)
	{
		ref = "refs/heads/" + rev;
	}
	else
	{
		return -1;//only refs/... and short head names are supported
	}
	if (this->read_ref_value(ref, sha, found) != 0) return -1;
	return found ? 0 : -1;
}

int Ccode_vcs_refs::read_head(std::string &ref_name, std::string &sha)
{
	std::string text;
	std::string path = this->ref_path("HEAD");
	bool found = false;

	ref_name.clear();
	sha.clear();
	if (this->odb->read_text(path, text, CODE_VCS_MAX_REF) != 0)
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
		//P129: the branch may live only in .code/packed-refs after "pack-refs --prune"
		if (this->read_ref_value(ref_name, sha, found) != 0) return -1;
		if (!found) return 0;//unborn branch: no parent yet
		return 0;//attached HEAD
	}
	if (!code_vcs_is_sha(text))
	{
		code_vcs_error("invalid HEAD: " + path);
		return -1;
	}
	sha = code_vcs_lower(text);
	return 1;//detached HEAD
}

int Ccode_vcs_refs::append_reflog(const std::string &path, const std::string &old_sha,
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

//reflog identity text is "<name> <email> <unix> <tz>", so it may contain '<'/'>' (the
//name/email validator rejects those); only printable ASCII and a bounded length are checked
static bool code_vcs_is_valid_reflog_ident(const std::string &text)
{
	size_t i;

	if (text.empty() || text.size() > 512) return false;
	for (i = 0; i < text.size(); ++i)
	{
		unsigned char c = (unsigned char)text[i];
		if (c < 0x20 || c == 0x7f) return false;
	}
	return true;
}

//read side of append_reflog: one entry per line "<old> <new> <ident>[\t<subject>]";
//a missing file is an empty reflog (0, not an error); a malformed line is skipped with a
//warning, a file that can not be read is an error so callers (reflog/gc) never act on a
//partially known reflog
int Ccode_vcs_refs::read_reflog(const std::string &path, std::vector<code_vcs_reflog_entry> &entries)
{
	std::string text;
	size_t pos = 0;
	int ret;

	entries.clear();
	if (!code_vcs_file_exists(path)) return 0;
	ret = this->odb->read_text(path, text, CODE_VCS_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("reflog too large (max 64 MiB): " + path);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read reflog: " + path);
		return 1;
	}
	while (pos < text.size())
	{
		size_t end = text.find('\n', pos);
		std::string line;
		code_vcs_reflog_entry entry;
		size_t sp1;
		size_t sp2;
		std::string rest;
		size_t tab;

		if (end == std::string::npos)
		{
			line = text.substr(pos);
			pos = text.size();
		}
		else
		{
			line = text.substr(pos, end - pos);
			pos = end + 1;
		}
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (line.empty()) continue;
		sp1 = line.find(' ');
		sp2 = (sp1 == std::string::npos) ? std::string::npos : line.find(' ', sp1 + 1);
		if (sp1 == std::string::npos || sp2 == std::string::npos)
		{
			code_vcs_warn("invalid reflog line, skipped: " + path);
			continue;
		}
		entry.old_sha = line.substr(0, sp1);
		entry.new_sha = line.substr(sp1 + 1, sp2 - sp1 - 1);
		if (!code_vcs_is_sha(entry.old_sha) || !code_vcs_is_sha(entry.new_sha))
		{
			code_vcs_warn("invalid reflog object name, skipped: " + path);
			continue;
		}
		entry.old_sha = code_vcs_lower(entry.old_sha);
		entry.new_sha = code_vcs_lower(entry.new_sha);
		rest = line.substr(sp2 + 1);
		tab = rest.find('\t');
		if (tab == std::string::npos)
		{
			entry.ident = rest;
		}
		else
		{
			entry.ident = rest.substr(0, tab);
			entry.message = rest.substr(tab + 1);
		}
		code_vcs_trim(entry.ident);
		if (!code_vcs_is_valid_reflog_ident(entry.ident))
		{
			code_vcs_warn("invalid reflog identity, skipped: " + path);
			continue;
		}
		entries.push_back(entry);
	}
	return 0;
}

int Ccode_vcs_refs::update_ref_atomic(const std::string &ref_name, const std::string &new_sha,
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
		path = this->ref_path("HEAD");
	}
	else
	{
		if (!code_vcs_is_valid_ref_name(ref_name))
		{
			code_vcs_error("invalid ref name: " + ref_name);
			return 1;
		}
		path = this->ref_path(ref_name);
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

//P129/P130: a ref exists when its loose file exists (the value itself is validated by the
//readers, so a corrupt loose file still counts as existing and is not silently overwritten)
//or, after "pack-refs --prune" removed the loose file, when the shared merge reader finds
//the packed entry. A malformed packed store stays an error for the caller's value read.
bool Ccode_vcs_refs::ref_exists(const std::string &ref_name)
{
	std::string sha;
	bool found = false;

	if (!code_vcs_is_valid_ref_name(ref_name)) return false;
	if (code_vcs_file_exists(this->ref_path(ref_name))) return true;
	if (code_vcs_read_repo_ref(this->repo_dir, ref_name, sha, found) != 0) return false;
	return found;
}

int Ccode_vcs_refs::create_ref_locked(const std::string &ref_name, const std::string &sha)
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
	path = this->ref_path(ref_name);
	parent = code_vcs_parent(path);
	if (!parent.empty() && code_vcs_make_dirs(parent) != 0)
	{
		code_vcs_error("can not create ref directory: " + parent);
		return 1;
	}
	return code_vcs_write_file_locked(path, sha + "\n");
}

int Ccode_vcs_refs::write_head_atomic(const std::string &text)
{
	return code_vcs_write_file_locked(this->ref_path("HEAD"), text);
}

int Ccode_vcs_refs::resolve_commit(const std::string &rev, std::string &oid)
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
	if (!this->odb->has_object(oid))
	{
		code_vcs_error("unknown revision: " + use);
		return 1;
	}
	if (this->odb->read_object_any(oid, type, payload) != 0) return 1;
	if (type != "commit")
	{
		code_vcs_error("not a commit: " + oid);
		return 1;
	}
	return this->odb->parse_commit(oid, payload, commit);
}

//P129/P130: list_refs is the union of the loose refs below `prefix` and the packed-refs
//entries below it; a loose ref overrides the packed entry with the same name (git
//precedence), and the std::map keeps the result byte sorted. A missing loose directory is
//not an error. Delegates to the shared reader used by the remote protocol.
int Ccode_vcs_refs::list_refs(const std::string &prefix, std::map<std::string, std::string> &refs)
{
	return code_vcs_list_repo_refs(this->repo_dir, prefix, refs);
}

//P129/P130: walking one loose ref directory tree, delegating to the shared walker so the
//local refs layer and the repository-path readers share one layout rule.
int Ccode_vcs_refs::walk_refs(const std::string &dir, const std::string &prefix,
	std::map<std::string, std::string> &refs, int depth)
{
	return code_vcs_refs_walk(dir, prefix, refs, depth);
}

//P129: "vcs pack-refs [--prune]". The current .code/packed-refs is read first, then every
//loose refs/heads/* and refs/tags/* ref is overlaid on it (a loose ref wins), so a repeated
//run is idempotent and an updated loose ref replaces its old packed value. The file is
//written through a same-directory temporary file + atomic rename. An annotated tag gets a
//"^<peeled oid>" line when the tag object is still in the object store (best effort: a
//missing tag object only drops the peel line, the ref line is always written). With prune
//the loose ref files whose value is now packed are removed and the empty ref directories
//are deleted; a loose ref changed by a concurrent update is kept.
int Ccode_vcs_refs::pack_refs(bool prune, int &packed_count, int &pruned_count)
{
	static const char *prefixes[] = { "refs/heads", "refs/tags" };
	std::map<std::string, std::string> refs;
	std::map<std::string, std::string> loose;
	std::map<std::string, std::string>::const_iterator it;
	std::string text = "# pack-refs with: peeled fully-peeled sorted\n";
	std::string path = code_vcs_join(this->repo_dir, "packed-refs");
	size_t i;

	packed_count = 0;
	pruned_count = 0;
	if (this->read_packed_refs(refs) != 0) return 1;
	for (i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i)
	{
		std::string dir = code_vcs_join(this->repo_dir, prefixes[i]);

		if (!code_vcs_dir_exists(dir)) continue;
		if (this->walk_refs(dir, prefixes[i], loose, 0) != 0) return 1;
	}
	for (it = loose.begin(); it != loose.end(); ++it) refs[it->first] = it->second;
	if (refs.empty())
	{
		code_vcs_error("no refs to pack");
		return 1;
	}
	for (it = refs.begin(); it != refs.end(); ++it)
	{
		text += it->second + " " + it->first + "\n";
		if (code_vcs_refs_under_prefix(it->first, "refs/tags") &&
			this->odb->has_object(it->second))
		{
			std::string peeled;

			if (this->peel_tag(it->second, peeled) == 0 && peeled != it->second)
			{
				text += "^" + peeled + "\n";
			}
		}
	}
	if (code_vcs_refs_write_packed(path, text) != 0) return 1;
	packed_count = (int)refs.size();
	if (!prune) return 0;
	for (it = loose.begin(); it != loose.end(); ++it)
	{
		const char *category = code_vcs_refs_under_prefix(it->first, "refs/tags") ?
			"refs/tags" : "refs/heads";
		std::string ref_path = this->ref_path(it->first);
		std::string value;

		if (!code_vcs_file_exists(ref_path)) continue;//already gone
		if (this->odb->read_text(ref_path, value, CODE_VCS_MAX_REF) != 0)
		{
			code_vcs_warn("can not read loose ref, kept: " + it->first);
			continue;
		}
		code_vcs_trim(value);
		if (!code_vcs_is_sha(value) || code_vcs_lower(value) != it->second)
		{
			code_vcs_warn("loose ref changed, kept: " + it->first);
			continue;
		}
		if (remove(ref_path.c_str()) != 0)
		{
			code_vcs_error("can not remove loose ref: " + it->first);
			return 1;
		}
		++pruned_count;
		code_vcs_refs_remove_empty_parents(ref_path, code_vcs_join(this->repo_dir, category));
	}
	return 0;
}

//P131: delete one ref from both stores. The packed store is rewritten first (its validated
//text filtered of the target entry plus its peel line, then the P129 same-directory
//temporary file + atomic rename) and the loose file is removed after it, so a concurrent
//reader never sees the deleted ref resurrect from packed-refs once the loose file is gone.
//A missing packed-refs only removes the loose file; a packed-refs that exists but can not be
//read or parsed fails the delete instead of being silently rewritten. The now empty parent
//directories below refs/<category> are removed (the category directory itself stays), and
//the ref's own reflog file under logs/<ref_name> is deleted with it, like git deletes a
//branch reflog with the branch. `found` reports whether the ref existed; a missing ref is
//not an error (return 0, found=false). No HEAD reflog entry is appended for the deletion.
int Ccode_vcs_refs::delete_ref(const std::string &ref_name, bool &found)
{
	std::string packed_path;
	std::string path;
	std::string log_path;
	std::string category;
	bool removed = false;

	found = false;
	if (!code_vcs_is_valid_ref_name(ref_name))
	{
		code_vcs_error("invalid ref name: " + ref_name);
		return 1;
	}
	//no repository wired: never touch a path relative to the process cwd, both stores are empty
	if (this->repo_dir.empty()) return 0;
	packed_path = code_vcs_join(this->repo_dir, "packed-refs");
	if (code_vcs_file_exists(packed_path))
	{
		std::map<std::string, std::string> packed;
		std::string text;
		std::string out;
		int ret = code_vcs_refs_read_file(packed_path, text, CODE_VCS_MAX_FILE);

		if (ret == 2)
		{
			code_vcs_error("packed-refs too large (max 64 MiB): " + packed_path);
			return 1;
		}
		if (ret != 0)
		{
			code_vcs_error("can not read packed-refs: " + packed_path);
			return 1;
		}
		if (code_vcs_refs_parse_packed(text, packed_path, packed) != 0) return 1;
		code_vcs_refs_filter_packed(text, ref_name, out, removed);
		if (removed && code_vcs_refs_write_packed(packed_path, out) != 0) return 1;
	}
	path = this->ref_path(ref_name);
	if (code_vcs_file_exists(path))
	{
		if (remove(path.c_str()) != 0)
		{
			code_vcs_error("can not remove ref: " + path);
			return 1;
		}
		found = true;
	}
	if (removed) found = true;
	if (!found) return 0;
	category = code_vcs_refs_category(ref_name);
	code_vcs_refs_remove_empty_parents(path, code_vcs_join(this->repo_dir, category));
	log_path = code_vcs_join(this->repo_dir, code_vcs_join("logs", ref_name));
	if (code_vcs_file_exists(log_path))
	{
		if (remove(log_path.c_str()) != 0)
		{
			code_vcs_error("can not remove ref log: " + log_path);
			return 1;
		}
		code_vcs_refs_remove_empty_parents(log_path,
			code_vcs_join(this->repo_dir, code_vcs_join("logs", category)));
	}
	return 0;
}

int Ccode_vcs_refs::peel_tag(const std::string &oid, std::string &peeled)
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

		if (this->odb->read_object_any(current, type, payload) != 0) return 1;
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

int Ccode_vcs_refs::head_tree_files(std::map<std::string, std::string> &files)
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

		if (this->odb->read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			//a hand-written ref may point at a blob (P106 smoke does this): treat as unborn
			code_vcs_warn("HEAD is not a commit, treated as unborn: " + sha);
			return 0;
		}
		if (this->odb->parse_commit(sha, payload, commit) != 0) return 1;
	}
	return this->odb->flatten_tree(commit.tree, "", files, 0);
}

int Ccode_vcs_refs::resolve_checkout_target(const std::string &target, std::string &oid,
	std::string &branch, bool &detached)
{
	std::string ref_name;
	std::string ref_sha;
	bool found = false;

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
		//P129: the branch may live only in .code/packed-refs after "pack-refs --prune"
		if (!code_vcs_is_valid_ref_name(ref_name) ||
			this->read_ref_value(ref_name, ref_sha, found) != 0 || !found)
		{
			code_vcs_error("unknown revision: " + target);
			return 1;
		}
		oid = ref_sha;
	}
	if (!this->odb->has_object(oid))
	{
		code_vcs_error("unknown revision: " + target);
		return 1;
	}
	return 0;
}

}

#ifndef CODE_VCS_REFS_TEST
#define CODE_VCS_REFS_TEST 0//1
#endif

#if CODE_VCS_REFS_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
