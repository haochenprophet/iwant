#include "code_vcs_remote.h"
#include "code_vcs.h"
#include "code_vcs_pack.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

//Ccode_vcs_remote (P118): local path "remote" protocol of the vcs engine. The transport is
//the native repository layout itself: a remote is a local directory whose .code holds the
//same objects/refs files as the local repository, so fetch/push/clone only copy raw object
//files (verifying each content address) and write ref files through the ref lock+rename.
//Everything here is best effort for one writer: the lock file serializes the ref rename, but
//the old remote oid is read before the copy and is not re-checked under the lock (no CAS).
//P122 adds tag/prune/multi ref transport on top of the P118 one branch protocol:
//  - fetch <remote> [--tags] [--prune]: --tags also writes every remote refs/tags/* to the
//    local refs/tags/* (an already present equal tag is skipped, a different value is a
//    conflict and fails before any ref is written); --prune deletes the local
//    refs/remotes/<name>/* refs whose branch no longer exists on the remote;
//  - push <remote> --all / --tags: every local refs/heads/* branch / every refs/tags/* ref
//    travels in one pass; objects are copied with the tag aware reachability walk, a
//    non-fast-forward branch (or an already present tag with another value) is refused per
//    ref, the other refs are still pushed and the command exits 1.
//The P118 single branch push/fetch output lines stay byte-identical; the fetch line only
//gets the new "tags=T pruned=P" counters appended.
//P130: every remote ref read goes through the shared repository-path readers of
//code_vcs_refs.h (code_vcs_read_repo_ref/code_vcs_list_repo_refs: loose file first,
//<remote>/.code/packed-refs second, '^' peel lines skipped), never through a bare loose
//file check. So a remote folded by "pack-refs --prune" still yields the real old value for
//the push non-fast-forward/tag conflict decisions, its HEAD target counts as born, and
//fetch/push --all enumerate the packed heads/tags. Before P130 those reads were loose-only:
//a packed-only remote branch read as "none", which silently bypassed the non-ff guard.
//P132 closes the object-store half of the packed-remote gap:
//  - the object enumeration of fetch/clone is the union of the loose fan tree and the
//    entries of <remote>/.code/objects.pack.idx (the P121/P123/P124 VSPK container versions
//    1, 2 and 3 are accepted, so a remote folded by "gc --pack" or "pack --prune" needs no
//    "unpack" first). Every listed packed object is decoded through the object store reader
//    (loose first, then the pack decoder) and materialized as a loose object in the
//    receiving repository; the remote container itself is never transported. A pack
//    present without its index, an unreadable container or a malformed index/record fails
//    the command with "vcs_error: ..." and exit 1, so a fetch never commits a ref to a
//    partial object set;
//  - push still writes loose object files: when the remote already holds the oid inside its
//    objects.pack (and has no loose file for it), the object is written loose anyway,
//    because the transport never rewrites the remote pack and the read side prefers the
//    loose copy (P121 order). Fetch/clone keep skipping target objects their own pack
//    already stores, and an existing loose target object is never rewritten;
//  - fetch --prune deletes a stale tracking ref through Ccode_vcs_refs::delete_ref, so a
//    local packed-only refs/remotes/<name>/* ref disappears from both stores (P131
//    rewrites packed-refs atomically and removes the reflog and the empty directories);
//    every deleted ref prints the optional "vcs_fetch_prune_line <full ref name>" line.
//    "fetch --tags --prune" also deletes every local refs/tags/* ref the remote no longer
//    has, like git's --prune-tags: a local tag that was never pushed is pruned as well, so
//    the combination is opt-in and intentionally broad (a plain --prune never touches tags).
//P133 adds the force-with-lease guard of the single branch push ("push <remote> <branch>
//--force-with-lease"): the remote old value (P130 loose+packed read) is compared with the
//local tracking ref refs/remotes/<remote>/<branch> (same merge reader; a missing tracking ref
//means the lease expects "none"). Only an exact match allows the forced update - the
//non-fast-forward guard is skipped and the remote ref is moved through the same lock+rename -
//and the frozen "vcs_push=ok remote=<name> branch=<b> from=<old> to=<new> objects=<n>" line
//still reports the replaced remote value. A disagreement is "vcs_error: failed to push some
//refs (stale info)" + exit 1 with no object or ref written. --all/--tags take no option, so
//their combination with --force-with-lease is a usage error. Without the option the branch
//push keeps its fast-forward-only behavior. Like the non-ff guard this is a read-compare-write,
//not a compare-and-swap under the remote ref lock (the lock only serializes the rename).
//P136 closes the write side of the packed remote: after a successful push (objects copied and
//every ref/HEAD written) the remote loose object store is folded into the remote
//objects.pack when the remote already owns one - code_vcs_pack_merge_repo (code_vcs_pack.h)
//verifies/decodes the old pair, rewrites the cumulative v3 pack + index with the union of the
//old records and every remote loose object, renames the temporary files over the pair (pack
//first, then index, same convention as "pack"/"repack") and only then deletes the folded loose
//files and the empty fan directories. A remote without any pack file is left untouched: push
//never creates a pack. The frozen push summary lines keep their fields and append
//"packed=P" (P = remote loose object files folded by this push, 0 when the remote has no
//pack); the new remote pack record count and the deleted loose count are not printed. A
//corrupt/incomplete remote pair or a failed pack write prints
//"vcs_error: remote pack update failed: <detail>" and exits 1: the already copied loose
//objects and the already moved ref/HEAD stay (push has no rollback), but no
//"vcs_push=ok" line is printed. --all/--tags fold once after every ref was processed and
//only when no ref was refused. If the failure happens between the pack and the index
//rename the remote pair is left inconsistent (the documented two-rename window of the pack
//writer) and needs a manual repair; a failure before the first rename leaves the old pair
//and the loose files in place, so the next push repeats the fold (old == new, the loose
//copies already exist) and converges.

namespace n_code_vcs {

//------------------------------------------------------------------------------
//remote name and .code/config helpers
//------------------------------------------------------------------------------

//a remote name is one path component of refs/remotes/<name>/<branch>: keep it to the raw
//remote name format so the config key "remote.<name>.url" stays unambiguous
bool code_vcs_is_valid_remote_name(const std::string &name)
{
	size_t i;

	if (name.empty() || name.size() > CODE_VCS_REMOTE_MAX_NAME) return false;
	if (name == "." || name == ".." || name == "HEAD") return false;
	if (name[name.size() - 1] == '.') return false;
	if (name.find("..") != std::string::npos) return false;
	for (i = 0; i < name.size(); ++i)
	{
		unsigned char c = (unsigned char)name[i];
		bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
			(c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';

		if (!ok) return false;
	}
	return true;
}

//a config value must stay one text line: reject control bytes (a path on the native format
//never needs them and a CR/LF would split the key=value file)
static bool code_vcs_config_value_ok(const std::string &value)
{
	size_t i;

	if (value.empty() || value.size() > CODE_VCS_MAX_PATH) return false;
	for (i = 0; i < value.size(); ++i)
	{
		unsigned char c = (unsigned char)value[i];
		if (c < 0x20 || c == 0x7f) return false;
	}
	return true;
}

//read .code/config as text lines (CR of a CRLF pair stripped, empty lines dropped);
//a missing file is an empty configuration, an unreadable one is an error
int code_vcs_config_read(const std::string &path, std::vector<std::string> &lines)
{
	FILE *fp;
	std::string text;
	char buf[4096];
	size_t n;
	size_t start;
	size_t pos;

	lines.clear();
	fp = fopen(path.c_str(), "rb");
	if (!fp) return code_vcs_file_exists(path) ? -1 : 0;
	while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
	{
		if (text.size() + n > CODE_VCS_MAX_FILE)
		{
			code_vcs_error("configuration file too large: " + path);
			fclose(fp);
			return -1;
		}
		text.append(buf, n);
	}
	if (ferror(fp) != 0)
	{
		fclose(fp);
		return -1;
	}
	if (fclose(fp) != 0) return -1;
	start = 0;
	while (start <= text.size())
	{
		std::string line;

		pos = text.find('\n', start);
		if (pos == std::string::npos) line = text.substr(start);
		else line = text.substr(start, pos - start);
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		if (!line.empty()) lines.push_back(line);
		if (pos == std::string::npos) break;
		start = pos + 1;
	}
	return 0;
}

int code_vcs_config_get(const std::vector<std::string> &lines, const std::string &key,
	std::string &value)
{
	size_t i;

	value.clear();
	if (key.empty()) return 1;
	for (i = 0; i < lines.size(); ++i)
	{
		size_t eq = lines[i].find('=');

		if (eq == std::string::npos || eq == 0) continue;
		if (eq != key.size()) continue;
		if (lines[i].compare(0, key.size(), key) != 0) continue;
		value = lines[i].substr(eq + 1);
		return 0;
	}
	return 1;
}

static std::string code_vcs_config_text(const std::vector<std::string> &lines)
{
	std::string text;
	size_t i;

	for (i = 0; i < lines.size(); ++i)
	{
		text += lines[i];
		text += '\n';
	}
	return text;
}

int code_vcs_config_set(const std::string &path, const std::string &key, const std::string &value)
{
	std::vector<std::string> lines;
	std::vector<std::string> out;
	std::string entry = key + "=" + value;
	bool replaced = false;
	size_t i;

	if (key.empty() || !code_vcs_config_value_ok(value))
	{
		code_vcs_error("invalid configuration entry: " + key);
		return 1;
	}
	if (code_vcs_config_read(path, lines) != 0)
	{
		code_vcs_error("can not read configuration file: " + path);
		return 1;
	}
	for (i = 0; i < lines.size(); ++i)
	{
		size_t eq = lines[i].find('=');

		if (eq != std::string::npos && eq == key.size() &&
			lines[i].compare(0, key.size(), key) == 0)
		{
			if (!replaced)
			{
				out.push_back(entry);//replace the first occurrence, drop duplicates
				replaced = true;
			}
			continue;
		}
		out.push_back(lines[i]);
	}
	if (!replaced) out.push_back(entry);
	if (code_vcs_write_file_locked(path, code_vcs_config_text(out)) != 0)
	{
		code_vcs_error("can not write configuration file: " + path);
		return 1;
	}
	return 0;
}

int code_vcs_config_remove(const std::string &path, const std::string &key)
{
	std::vector<std::string> lines;
	std::vector<std::string> out;
	bool removed = false;
	size_t i;

	if (key.empty()) return 1;
	if (code_vcs_config_read(path, lines) != 0)
	{
		code_vcs_error("can not read configuration file: " + path);
		return 1;
	}
	for (i = 0; i < lines.size(); ++i)
	{
		size_t eq = lines[i].find('=');

		if (eq != std::string::npos && eq == key.size() &&
			lines[i].compare(0, key.size(), key) == 0)
		{
			removed = true;
			continue;
		}
		out.push_back(lines[i]);
	}
	if (!removed)
	{
		code_vcs_error("configuration key not found: " + key);
		return 1;
	}
	if (code_vcs_write_file_locked(path, code_vcs_config_text(out)) != 0)
	{
		code_vcs_error("can not write configuration file: " + path);
		return 1;
	}
	return 0;
}

int code_vcs_config_list_remotes(const std::string &path, std::map<std::string, std::string> &remotes)
{
	std::vector<std::string> lines;
	size_t i;

	remotes.clear();
	if (code_vcs_config_read(path, lines) != 0)
	{
		code_vcs_error("can not read configuration file: " + path);
		return 1;
	}
	for (i = 0; i < lines.size(); ++i)
	{
		size_t eq = lines[i].find('=');
		std::string left;
		std::string name;
		std::string value;

		if (eq == std::string::npos) continue;
		left = lines[i].substr(0, eq);
		if (left.size() <= strlen("remote.") + strlen(".url")) continue;
		if (left.compare(0, strlen("remote."), "remote.") != 0) continue;
		if (left.compare(left.size() - strlen(".url"), strlen(".url"), ".url") != 0) continue;
		name = left.substr(strlen("remote."),
			left.size() - strlen("remote.") - strlen(".url"));
		value = lines[i].substr(eq + 1);
		if (!code_vcs_is_valid_remote_name(name))
		{
			code_vcs_warn("invalid remote entry, skipped: " + left);
			continue;
		}
		if (value.empty())
		{
			code_vcs_warn("empty remote path, skipped: " + name);
			continue;
		}
		remotes[name] = value;
	}
	return 0;
}

//------------------------------------------------------------------------------
//local repository path and bare skeleton helpers
//------------------------------------------------------------------------------

//P164: remote URL scheme layer. Only local paths and file:// URLs are accepted; network
//transports (http/https/ssh/git) are recognized and rejected with an actionable error so
//the failure is never a confusing "repository not found".
int code_vcs_remote_resolve_url(const std::string &raw, const std::string &base,
	std::string &path, std::string &scheme)
{
	std::string rest;
	size_t pos;

	path.clear();
	scheme.clear();
	if (raw.empty()) return 1;
	pos = raw.find("://");
	if (pos != std::string::npos)
	{
		scheme = raw.substr(0, pos);
		if (scheme != "file") return 2;
		rest = raw.substr(pos + 3);
		if (rest.empty()) return 1;
		if (rest.size() >= 3 && rest[0] == '/' && rest[2] == ':') rest = rest.substr(1);//file:///E:/repo
		if (!code_vcs_is_abs(rest)) return 1;
		path = code_vcs_normalize(rest);
		return 0;
	}
	rest = raw;
	if (!code_vcs_is_abs(rest)) rest = code_vcs_join(base, rest);
	path = code_vcs_normalize(rest);
	return 0;
}

int code_vcs_remote_locate(const std::string &path, std::string &code_dir)
{
	std::string root = code_vcs_normalize(path);
	std::string nested;
	std::vector<std::string> names;
	std::vector<int> is_dir;

	code_dir.clear();
	if (root.empty()) return 2;
	if (code_vcs_file_exists(root)) return 2;//a regular file is never a repository
	nested = code_vcs_join(root, ".code");
	if (code_vcs_dir_exists(nested))
	{
		if (!code_vcs_dir_exists(code_vcs_join(nested, "objects"))) return 2;
		code_dir = nested;
		return 0;
	}
	if (code_vcs_dir_exists(code_vcs_join(root, "objects")) &&
		code_vcs_file_exists(code_vcs_join(root, "HEAD")))
	{
		code_dir = root;//the caller pointed straight at a .code directory
		return 0;
	}
	if (!code_vcs_dir_exists(root)) return 1;
	if (code_vcs_list_dir(root, names, is_dir) != 0) return 2;
	if (names.empty()) return 1;//an empty directory can still receive "init --bare"
	return 2;
}

int code_vcs_init_bare_repo(const std::string &root, std::string &err)
{
	std::string dot;
	std::string head;
	std::string index;

	err.clear();
	if (root.empty() || root.size() > CODE_VCS_MAX_PATH - 32)
	{
		err = "invalid repository path";
		return 1;
	}
	dot = code_vcs_join(root, ".code");
	if (code_vcs_make_dirs(code_vcs_join(dot, "objects")) != 0 ||
		code_vcs_make_dirs(code_vcs_join(code_vcs_join(dot, "refs"), "heads")) != 0)
	{
		err = "can not create repository directories under: " + root;
		return 1;
	}
	head = code_vcs_join(dot, "HEAD");
	if (!code_vcs_file_exists(head))
	{
		if (code_vcs_write_file(head, CODE_VCS_REMOTE_HEAD_DEFAULT,
			strlen(CODE_VCS_REMOTE_HEAD_DEFAULT)) != 0)
		{
			err = "can not write HEAD: " + head;
			return 1;
		}
	}
	index = code_vcs_join(dot, "index");
	if (!code_vcs_file_exists(index))
	{
		if (code_vcs_write_file(index, "", 0) != 0)
		{
			err = "can not write index: " + index;
			return 1;
		}
	}
	return 0;
}

//------------------------------------------------------------------------------
//object transport helpers (loose object files + the VSPK container of the native format)
//------------------------------------------------------------------------------

//P132: little endian words of the VSPK/VSPI containers. The readers below only need the pack
//header version/count and the u64 record offsets of the index; the payload decode stays in
//Ccode_vcs_pack (code_vcs_pack_read_object via the object store fallback).
static unsigned int code_vcs_remote_get_u32(const unsigned char *p)
{
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8) |
		((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

static unsigned long long code_vcs_remote_get_u64(const unsigned char *p)
{
	unsigned long long low = (unsigned long long)code_vcs_remote_get_u32(p);
	unsigned long long high = (unsigned long long)code_vcs_remote_get_u32(p + 4);

	return low | (high << 32);
}

//byte size of one file, used to bound the pack record offsets (0 ok / 1 error)
static int code_vcs_remote_file_size(const std::string &path, unsigned long long &size)
{
	FILE *fp;
	long long end;

	size = 0;
	fp = fopen(path.c_str(), "rb");
	if (!fp) return 1;
#if WINDOWS_OS
	if (_fseeki64(fp, 0, SEEK_END) != 0)
	{
		fclose(fp);
		return 1;
	}
	end = (long long)_ftelli64(fp);
#else
	if (fseeko(fp, 0, SEEK_END) != 0)
	{
		fclose(fp);
		return 1;
	}
	end = (long long)ftello(fp);
#endif
	if (fclose(fp) != 0) return 1;
	if (end < 0) return 1;
	size = (unsigned long long)end;
	return 0;
}

//read the 12 byte objects.pack header: magic/version/count (0 ok, 1 can not read, 2 bad magic)
static int code_vcs_remote_read_pack_header(const std::string &path, unsigned int &version,
	unsigned int &count)
{
	FILE *fp;
	unsigned char header[CODE_VCS_PACK_HEADER];

	version = 0;
	count = 0;
	fp = fopen(path.c_str(), "rb");
	if (!fp) return 1;
	if (fread(header, 1, sizeof(header), fp) != sizeof(header))
	{
		fclose(fp);
		return 1;
	}
	if (fclose(fp) != 0) return 1;
	if (memcmp(header, CODE_VCS_PACK_MAGIC, 4) != 0) return 2;
	version = code_vcs_remote_get_u32(header + 4);
	count = code_vcs_remote_get_u32(header + 8);
	return 0;
}

//P132: enumerate every object held only inside <code>/objects.pack, by validating the pair
//first: the index magic/version/exact size, the strictly oid sorted entries with a record
//offset inside the pack record area, and the pack header (VSPK magic, version 1/2/3 read by
//P121/P123/P124, the same object count). A repository with neither file has no packed
//objects; a half pair or a malformed container is an error, because a fetch must never
//commit a ref to an object set it could only partially transport.
static int code_vcs_remote_scan_pack(Ccode_vcs_odb &odb, const std::string &code_dir,
	std::vector<std::string> &oids)
{
	std::string pack_path = code_vcs_join(code_dir, "objects.pack");
	std::string index_path = code_vcs_join(code_dir, "objects.pack.idx");
	std::vector<unsigned char> index;
	std::vector<std::string> packed;
	bool pack_exists = code_vcs_file_exists(pack_path);
	bool index_exists = code_vcs_file_exists(index_path);
	unsigned long long pack_size = 0;
	unsigned long long expected_size;
	unsigned int pack_version = 0;
	unsigned int pack_count = 0;
	unsigned int index_version;
	unsigned int index_count;
	size_t i;
	int ret;

	if (!pack_exists && !index_exists) return 0;
	if (!pack_exists || !index_exists)
	{
		code_vcs_error("incomplete packed object store: " + code_dir);
		return 1;
	}
	ret = odb.read_file(index_path, index, CODE_VCS_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("pack index too large: " + index_path);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read pack index: " + index_path);
		return 1;
	}
	if (index.size() < (size_t)CODE_VCS_PACK_INDEX_HEADER ||
		memcmp(&index[0], CODE_VCS_PACK_INDEX_MAGIC, 4) != 0)
	{
		code_vcs_error("invalid pack index: " + index_path);
		return 1;
	}
	index_version = code_vcs_remote_get_u32(&index[4]);
	index_count = code_vcs_remote_get_u32(&index[8]);
	if (index_version != CODE_VCS_PACK_INDEX_VERSION ||
		index_count > CODE_VCS_PACK_MAX_OBJECTS)
	{
		code_vcs_error("unsupported pack index: " + index_path);
		return 1;
	}
	expected_size = (unsigned long long)CODE_VCS_PACK_INDEX_HEADER +
		(unsigned long long)CODE_VCS_PACK_INDEX_ENTRY * (unsigned long long)index_count;
	if ((unsigned long long)index.size() != expected_size)
	{
		code_vcs_error("pack index size mismatch: " + index_path);
		return 1;
	}
	if (code_vcs_remote_file_size(pack_path, pack_size) != 0 ||
		pack_size < (unsigned long long)(CODE_VCS_PACK_HEADER + CODE_VCS_PACK_TRAILER))
	{
		code_vcs_error("can not read pack: " + pack_path);
		return 1;
	}
	ret = code_vcs_remote_read_pack_header(pack_path, pack_version, pack_count);
	if (ret != 0)
	{
		code_vcs_error("invalid pack header: " + pack_path);
		return 1;
	}
	if ((pack_version != CODE_VCS_PACK_VERSION &&
		pack_version != CODE_VCS_PACK_VERSION_STORED &&
		pack_version != CODE_VCS_PACK_VERSION_LEGACY) ||
		pack_count != index_count)
	{
		code_vcs_error("invalid pack header: " + pack_path);
		return 1;
	}
	packed.reserve((size_t)index_count);
	for (i = 0; i < (size_t)index_count; ++i)
	{
		size_t base = (size_t)CODE_VCS_PACK_INDEX_HEADER +
			(size_t)CODE_VCS_PACK_INDEX_ENTRY * i;
		std::string oid = code_vcs_bytes_to_hex(&index[base], 32);
		unsigned long long offset = code_vcs_remote_get_u64(&index[base + 32]);
		unsigned long long record_limit = pack_size - (unsigned long long)CODE_VCS_PACK_TRAILER;

		//the subtraction form avoids wrapping a hostile 64 bit offset; the exact record
		//layout is re-checked by the pack decoder when the object payload is read
		if (record_limit < (unsigned long long)CODE_VCS_PACK_RECORD_HEADER ||
			offset < (unsigned long long)CODE_VCS_PACK_HEADER ||
			offset > record_limit - (unsigned long long)CODE_VCS_PACK_RECORD_HEADER ||
			(!packed.empty() && !(packed.back() < oid)))
		{
			code_vcs_error("invalid pack index entry: " + oid);
			return 1;
		}
		packed.push_back(oid);
	}
	oids.insert(oids.end(), packed.begin(), packed.end());
	return 0;
}

//every object of a .code repository: the loose files under <code>/objects/<2 hex>/<62 hex>
//plus the objects listed by <code>/objects.pack.idx (P132). Payload bytes are left to the
//caller, which copies them through the object store readers (loose first, then the P121/
//P123/P124 pack fallback), so a remote folded by "gc --pack"/"pack --prune" transports its
//whole object store without an "unpack" step. Temporary files are not part of the format.
static int code_vcs_remote_scan_objects(Ccode_vcs_odb &odb, const std::string &code_dir,
	std::vector<std::string> &oids)
{
	std::string objects = code_vcs_join(code_dir, "objects");
	std::vector<std::string> fans;
	std::vector<int> fan_dir;
	size_t i;

	oids.clear();
	if (!code_vcs_dir_exists(objects))
	{
		//P132: a packed-only repository may have lost the empty fan directory tree; only a
		//repository with neither a loose nor a packed store is missing its object store
		if (!code_vcs_file_exists(code_vcs_join(code_dir, "objects.pack")) &&
			!code_vcs_file_exists(code_vcs_join(code_dir, "objects.pack.idx")))
		{
			code_vcs_error("no object store: " + objects);
			return 1;
		}
	}
	else
	{
		if (code_vcs_list_dir(objects, fans, fan_dir) != 0)
		{
			code_vcs_error("can not open object store: " + objects);
			return 1;
		}
		for (i = 0; i < fans.size(); ++i)
		{
			std::string fan;
			std::vector<std::string> names;
			std::vector<int> name_dir;
			size_t k;

			if (!fan_dir[i]) continue;
			if (fans[i].size() != 2) continue;
			fan = code_vcs_join(objects, fans[i]);
			if (code_vcs_list_dir(fan, names, name_dir) != 0)
			{
				code_vcs_error("can not open object directory: " + fan);
				return 1;
			}
			for (k = 0; k < names.size(); ++k)
			{
				std::string oid;

				if (name_dir[k]) continue;
				if (names[k].size() != 62) continue;
				oid = fans[i] + names[k];
				if (!code_vcs_is_sha(oid)) continue;
				oids.push_back(oid);
			}
		}
	}
	if (code_vcs_remote_scan_pack(odb, code_dir, oids) != 0) return 1;
	std::sort(oids.begin(), oids.end());
	oids.erase(std::unique(oids.begin(), oids.end()), oids.end());
	return 0;
}

//copy the listed objects that the target store lacks; every copied object is re-hashed and
//must keep its name, so a corrupted remote object is an error instead of a silent overwrite.
//P132 `prefer_loose` is the push direction: the target is the remote repository, whose
//objects.pack the transport never rewrites, so an object that only the remote pack holds gets
//a loose copy (the loose store stays the primary/read-first one) instead of being skipped.
//Fetch/clone pass false: a target object their own pack already holds is readable and is not
//unpacked, and an existing loose target file is never rewritten in either direction.
static int code_vcs_remote_copy_into(Ccode_vcs_odb &from_odb, Ccode_vcs_odb &to_odb,
	const std::vector<std::string> &oids, unsigned int &copied, bool prefer_loose)
{
	size_t i;

	copied = 0;
	if (oids.size() > CODE_VCS_REMOTE_MAX_OBJECTS)
	{
		code_vcs_error("too many objects to transfer");
		return 1;
	}
	for (i = 0; i < oids.size(); ++i)
	{
		const std::string &oid = oids[i];
		std::vector<unsigned char> object;
		std::string sha;

		if (!code_vcs_is_sha(oid))
		{
			code_vcs_error("invalid object name: " + oid);
			return 1;
		}
		if (code_vcs_file_exists(to_odb.object_path(oid))) continue;//content address: same bytes
		if (!prefer_loose && to_odb.has_object(oid)) continue;//readable from the target pack
		if (from_odb.read_object(oid, object) != 0) return 1;
		if (from_odb.hash_blob(object, sha) != 0) return 1;
		if (code_vcs_lower(sha) != oid)
		{
			code_vcs_error("corrupt object: " + oid);
			return 1;
		}
		if (to_odb.store_object(oid, object) != 0) return 1;
		++copied;
	}
	return 0;
}

//P136: after a successful push the remote loose object store is folded into the remote
//objects.pack when that remote already has one (code_vcs_pack_merge_repo of code_vcs_pack.h
//verifies and decodes the old pair, rewrites the cumulative v3 pack with the union of the
//old records and every remote loose object, replaces the pair through temporary files +
//rename and removes the folded loose files and the empty fan directories). A remote without
//a pack is left untouched: push never creates a pack, and `packed` stays 0. A corrupt pair
//or a failed write is reported as "vcs_error: remote pack update failed: <detail>" (exit 1)
//with the already copied loose objects and refs in place, so the push is never reported as
//successful. Every remote loose object counts into `packed` (the objects push just copied
//plus the loose copies of objects the pack already held, which are dropped from the loose
//tree). `objects`/`removed` are the merged pack record count and the deleted loose count.
static int code_vcs_remote_update_pack(const std::string &remote_code,
	unsigned long long &packed)
{
	std::string err;
	unsigned long long objects = 0;
	unsigned long long removed = 0;

	packed = 0;
	if (code_vcs_pack_merge_repo(remote_code, packed, objects, removed, err) != 0)
	{
		code_vcs_error("remote pack update failed: " + err);
		return 1;
	}
	return 0;
}

//tag payload starts with "object <64 hex>\n<type> ..."; returns the target object name
static int code_vcs_remote_tag_target(const std::vector<unsigned char> &payload,
	std::string &target)
{
	std::string text;
	size_t end;

	target.clear();
	if (!payload.empty()) text.assign((const char *)&payload[0], payload.size());
	if (text.size() < 7 || text.compare(0, 7, "object ") != 0) return 1;
	end = text.find('\n', 7);
	if (end == std::string::npos) end = text.size();
	target = code_vcs_lower(text.substr(7, end - 7));
	return code_vcs_is_sha(target) ? 0 : 1;
}

//collect every object reachable from one starting object: a commit contributes its tree and
//every parent, a tree every child object, an annotated tag its target object (the tag object
//itself travels, so the target chain has to travel with it) and a blob is a leaf. The walk
//is iterative and guarded by CODE_VCS_REMOTE_MAX_OBJECTS; an unreadable object is an error
//(a push must never leave the remote ref pointing at a partial object set).
static int code_vcs_remote_collect_object(Ccode_vcs_odb &odb, const std::string &start_oid,
	std::vector<std::string> &oids)
{
	std::vector<std::string> queue;
	std::map<std::string, char> seen;
	size_t head = 0;

	oids.clear();
	if (!code_vcs_is_sha(start_oid))
	{
		code_vcs_error("invalid object name to push: " + start_oid);
		return 1;
	}
	queue.push_back(start_oid);
	while (head < queue.size())
	{
		std::string current = queue[head++];
		std::string type;
		std::vector<unsigned char> payload;

		if (seen.find(current) != seen.end()) continue;
		if (seen.size() >= (size_t)CODE_VCS_REMOTE_MAX_OBJECTS)
		{
			code_vcs_error("too many objects to push");
			return 1;
		}
		seen[current] = 1;
		if (odb.read_object_any(current, type, payload) != 0) return 1;
		oids.push_back(current);
		if (type == "commit")
		{
			code_vcs_commit commit;
			size_t i;

			if (odb.parse_commit(current, payload, commit) != 0) return 1;
			queue.push_back(commit.tree);
			for (i = 0; i < commit.parents.size(); ++i) queue.push_back(commit.parents[i]);
		}
		else if (type == "tree")
		{
			size_t pos = 0;

			while (pos < payload.size())
			{
				size_t sp = pos;
				size_t nul;
				std::string child;

				while (sp < payload.size() && payload[sp] != ' ') ++sp;
				if (sp >= payload.size() || sp == pos)
				{
					code_vcs_error("corrupt tree object: " + current);
					return 1;
				}
				nul = sp + 1;
				while (nul < payload.size() && payload[nul] != 0) ++nul;
				if (nul >= payload.size() || nul == sp + 1 || nul + 33 > payload.size())
				{
					code_vcs_error("corrupt tree object: " + current);
					return 1;
				}
				child = code_vcs_bytes_to_hex(&payload[nul + 1], 32);
				queue.push_back(child);
				pos = nul + 33;
			}
		}
		else if (type == "tag")
		{
			std::string target;

			if (code_vcs_remote_tag_target(payload, target) != 0)
			{
				code_vcs_error("corrupt tag object: " + current);
				return 1;
			}
			queue.push_back(target);
		}
		else if (type != "blob")
		{
			code_vcs_error("unsupported object type to push: " + type);
			return 1;
		}
	}
	return 0;
}

//a remote HEAD is "first" when the file is missing, unreadable as a ref, or its target ref
//does not exist yet: only then does push move it to the first pushed branch. The target is
//resolved through the shared loose+packed reader (P130), so a HEAD pointing at a branch that
//"pack-refs --prune" folded into .code/packed-refs is born, not unborn.
static int code_vcs_remote_head_unborn(Ccode_vcs_odb &remote_odb, const std::string &remote_code,
	bool &unborn)
{
	std::string head_path = code_vcs_join(remote_code, "HEAD");
	std::string text;

	unborn = false;
	if (!code_vcs_file_exists(head_path))
	{
		unborn = true;
		return 0;
	}
	if (remote_odb.read_text(head_path, text, CODE_VCS_MAX_REF) != 0)
	{
		code_vcs_error("can not read remote HEAD: " + head_path);
		return 1;
	}
	code_vcs_trim(text);
	if (text.size() >= 4 && text.compare(0, 4, "ref:") == 0)
	{
		std::string target = text.substr(4);
		std::string target_sha;
		bool found = false;

		code_vcs_trim(target);
		if (!code_vcs_is_valid_ref_name(target))
		{
			unborn = true;
			return 0;
		}
		if (code_vcs_read_repo_ref(remote_code, target, target_sha, found) != 0) return 1;
		if (!found) unborn = true;
		return 0;
	}
	if (!code_vcs_is_sha(text)) unborn = true;
	return 0;
}

//------------------------------------------------------------------------------
//remote ref reads / local ref deletes (P122 tag sync and prune, P130 packed merge, P132)
//------------------------------------------------------------------------------

//P130: remote refs are read through the shared repository-path readers of code_vcs_refs.h
//(code_vcs_read_repo_ref/code_vcs_list_repo_refs: loose first, then <code>/packed-refs).
//Keeping the loose-only reader locally is what let a packed-only remote look like "no ref".
//P132: fetch --prune no longer deletes the tracking ref file itself: it calls
//Ccode_vcs_refs::delete_ref (P131), which removes the ref from the loose tree AND the local
//packed-refs file in the safe order, so a packed-only local tracking ref can not survive the
//prune, and the ref's reflog plus the now empty directories are cleaned by that same path.

//------------------------------------------------------------------------------
//Ccode_vcs_remote
//------------------------------------------------------------------------------

Ccode_vcs_remote::Ccode_vcs_remote()
{
	this->my_init();
}

Ccode_vcs_remote::~Ccode_vcs_remote()
{
}

int Ccode_vcs_remote::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_remote";
	this->alias = "code_vcs_remote";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb = nullptr;
	this->refs = nullptr;
	this->tree = nullptr;
	this->commit = nullptr;
	return 0;
}

std::string Ccode_vcs_remote::config_path() const
{
	return code_vcs_join(this->repo_dir, CODE_VCS_REMOTE_CONFIG);
}

int Ccode_vcs_remote::find_remote(const std::string &name, std::string &url)
{
	std::map<std::string, std::string> remotes;
	std::map<std::string, std::string>::const_iterator it;

	url.clear();
	if (code_vcs_config_list_remotes(this->config_path(), remotes) != 0) return 1;
	it = remotes.find(name);
	if (it == remotes.end())
	{
		code_vcs_error("unknown remote: " + name);
		return 1;
	}
	url = it->second;
	return 0;
}

//remote [add <name> <path>] | [remove <name>]
int Ccode_vcs_remote::cmd_remote(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::map<std::string, std::string> remotes;
	std::map<std::string, std::string>::const_iterator it;
	std::string config;
	std::string name;
	std::string path;

	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	config = this->config_path();
	if (args.size() == 1)
	{
		if (code_vcs_config_list_remotes(config, remotes) != 0) return 1;
		for (it = remotes.begin(); it != remotes.end(); ++it)
		{
			printf("vcs_remote_line %s %s\n", it->first.c_str(), it->second.c_str());
		}
		printf("vcs_remote=ok remotes=%u\n", (unsigned int)remotes.size());
		return 0;
	}
	if (args[1] == "add")
	{
		std::vector<std::string> lines;
		std::string existing;

		if (args.size() != 4 || args[2].empty() || args[3].empty())
		{
			code_vcs_error("usage: remote add <name> <path>");
			return 1;
		}
		name = args[2];
		if (!code_vcs_is_valid_remote_name(name))
		{
			code_vcs_error("invalid remote name: " + name);
			return 1;
		}
		path = args[3];
		if (path.find("http://") == 0 || path.find("https://") == 0 || path.find("ftp://") == 0)
		{
			//P169: network remotes are stored verbatim; clone/fetch/push parse the url later
			if (!code_vcs_config_value_ok(path))
			{
				code_vcs_error("invalid remote url: " + args[3]);
				return 1;
			}
		}
		else
		{
			std::string resolved;
			std::string scheme;
			int r = code_vcs_remote_resolve_url(path, this->cwd, resolved, scheme);
			if (r == 2)
			{
				code_vcs_error("unsupported remote url scheme: " + scheme + " (only local paths and file:// urls are supported)");
				return 1;
			}
			if (r != 0)
			{
				code_vcs_error("invalid remote url: " + args[3]);
				return 1;
			}
			path = resolved;
		}
		if (!code_vcs_config_value_ok(path))
		{
			code_vcs_error("invalid remote path: " + args[3]);
			return 1;
		}
		if (code_vcs_config_read(config, lines) != 0)
		{
			code_vcs_error("can not read configuration file: " + config);
			return 1;
		}
		if (code_vcs_config_get(lines, "remote." + name + ".url", existing) == 0)
		{
			code_vcs_error("remote already exists: " + name);
			return 1;
		}
		if (code_vcs_config_set(config, "remote." + name + ".url", path) != 0) return 1;
		printf("vcs_remote_add=ok name=%s path=%s\n", name.c_str(), path.c_str());
		return 0;
	}
	if (args[1] == "remove")
	{
		std::vector<std::string> lines;
		std::string existing;

		if (args.size() != 3 || args[2].empty())
		{
			code_vcs_error("usage: remote remove <name>");
			return 1;
		}
		name = args[2];
		if (!code_vcs_is_valid_remote_name(name))
		{
			code_vcs_error("unknown remote: " + name);
			return 1;
		}
		if (code_vcs_config_read(config, lines) != 0)
		{
			code_vcs_error("can not read configuration file: " + config);
			return 1;
		}
		if (code_vcs_config_get(lines, "remote." + name + ".url", existing) != 0)
		{
			code_vcs_error("unknown remote: " + name);
			return 1;
		}
		if (code_vcs_config_remove(config, "remote." + name + ".url") != 0) return 1;
		printf("vcs_remote_remove=ok name=%s\n", name.c_str());
		return 0;
	}
	code_vcs_error("usage: remote | remote add <name> <path> | remote remove <name>");
	return 1;
}

//fetch <remote> [--tags] [--prune]: copy the remote object store (verifying every content
//address; P132 includes the remote objects.pack, decoded to loose objects), then move
//refs/remotes/<name>/<branch> for each remote refs/heads/*. --tags also writes every remote
//refs/tags/* to the local refs/tags/* (an equal local tag is skipped, a different one is a
//conflict and the command fails before any local ref is written). --prune deletes the local
//refs/remotes/<name>/* refs (and their reflogs) whose branch the remote no longer has,
//through Ccode_vcs_refs::delete_ref so both the loose and the packed store lose the ref;
//--tags --prune additionally deletes the local refs/tags/* refs the remote no longer has.
//Each deleted ref prints "vcs_fetch_prune_line <full ref name>". The P118 line prefix stays:
//refs keeps counting the remote heads plus tags read, "tags=T pruned=P" append the number of
//synced tag refs (0 without --tags) and the number of deleted stale refs (0 without --prune;
//the counter includes pruned tags, so it only grows for the new --tags --prune combination).
//P168: import one remote tree into the local repository. The local protocol fetches from a
//local .code directory; the url transport downloads the bundle into a temporary .code first and
//calls the same routine, so object copying (P132 pack decoding), tracking refs, tag conflict
//handling and --prune deletion are not duplicated.
int Ccode_vcs_remote::fetch_import(const std::string &name, const std::string &remote_code,
	bool sync_tags, bool prune, unsigned int &heads_count, unsigned int &objects,
	unsigned int &tags_written, unsigned int &pruned)
{
	std::map<std::string, std::string> heads;
	std::map<std::string, std::string> tags;
	std::map<std::string, std::string> tags_to_write;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> oids;
	std::string ident_line;
	code_vcs_ident ident;
	Ccode_vcs_odb remote_odb;
	unsigned int copied = 0;
	unsigned int refs = 0;
	unsigned int tags_synced = 0;
	unsigned int pruned_local = 0;

	remote_odb.repo_dir = remote_code;
	(void)pruned;

	remote_odb.repo_dir = remote_code;
	//P130: the remote heads/tags enumeration is the shared loose+packed merge read (a remote
	//folded by "pack-refs --prune" lists its branches/tags from .code/packed-refs)
	if (code_vcs_list_repo_refs(remote_code, "refs/heads", heads) != 0) return 1;
	if (code_vcs_list_repo_refs(remote_code, "refs/tags", tags) != 0) return 1;
	//a tag conflict is checked before anything local is written: fetch either syncs a tag or
	//refuses the whole command, it never leaves a half applied tag namespace behind
	if (sync_tags)
	{
		for (it = tags.begin(); it != tags.end(); ++it)
		{
			std::string local_sha;

			if (!code_vcs_is_valid_ref_name(it->first))
			{
				code_vcs_error("invalid remote tag ref: " + it->first);
				return 1;
			}
			if (!this->refs->ref_exists(it->first))
			{
				tags_to_write[it->first] = it->second;
				continue;
			}
			if (this->refs->resolve_rev(it->first, local_sha) != 0)
			{
				code_vcs_error("can not read local tag: " + it->first);
				return 1;
			}
			if (local_sha != it->second)
			{
				code_vcs_error("tag conflict: " + it->first + " local=" + local_sha +
					" remote=" + it->second);
				return 1;
			}
		}
	}
	if (code_vcs_remote_scan_objects(remote_odb, remote_code, oids) != 0) return 1;
	if (code_vcs_remote_copy_into(remote_odb, *this->odb, oids, copied, false) != 0) return 1;
	if (this->commit->read_ident("", "", ident) != 0) return 1;
	ident_line = code_vcs_ident_text(ident);
	for (it = heads.begin(); it != heads.end(); ++it)
	{
		std::string branch = it->first.substr(strlen("refs/heads/"));
		std::string tracking = std::string(CODE_VCS_REMOTE_REF_PREFIX) + name + "/" + branch;
		std::string old_sha;

		if (!code_vcs_is_valid_ref_name(tracking))
		{
			code_vcs_error("invalid remote-tracking ref: " + tracking);
			return 1;
		}
		if (this->refs->resolve_rev(tracking, old_sha) != 0) old_sha.clear();
		if (old_sha == it->second) continue;
		if (this->refs->update_ref_atomic(tracking, it->second, old_sha, ident_line,
			"fetch " + name) != 0) return 1;
	}
	for (it = tags_to_write.begin(); it != tags_to_write.end(); ++it)
	{
		//the object copy above covers the whole remote store, so it already materialized the
		//objects a remote packed tag points at (P132: packed objects are decoded to loose)
		if (!this->odb->has_object(it->second))
		{
			code_vcs_error("remote tag object missing: " + it->first);
			return 1;
		}
		if (this->refs->create_ref_locked(it->first, it->second) != 0) return 1;
		++tags_synced;
	}
	if (sync_tags) tags_synced = (unsigned int)tags.size();
	if (prune)
	{
		std::string tracking_root = std::string(CODE_VCS_REMOTE_REF_PREFIX) + name;
		std::map<std::string, std::string> stale_refs;
		std::map<std::string, std::string>::const_iterator stale;
		bool found = false;

		//P132: a stale tracking ref is removed through Ccode_vcs_refs::delete_ref, so a local
		//ref folded into .code/packed-refs disappears from both stores (P131 rewrites the
		//packed file atomically and drops the reflog); each deleted ref prints one line
		if (this->refs->list_refs(tracking_root, stale_refs) != 0) return 1;
		for (stale = stale_refs.begin(); stale != stale_refs.end(); ++stale)
		{
			std::string branch = stale->first.substr(tracking_root.size() + 1);

			if (heads.find("refs/heads/" + branch) != heads.end()) continue;
			if (this->refs->delete_ref(stale->first, found) != 0) return 1;
			if (!found) continue;//removed concurrently: never count what was not deleted
			printf("vcs_fetch_prune_line %s\n", stale->first.c_str());
			++pruned_local;
		}
		if (sync_tags)
		{
			//P132: "--tags --prune" also drops the local tags the remote no longer has, like
			//git --prune-tags: a local tag that was never pushed counts as remote-deleted too
			std::map<std::string, std::string> local_tags;
			std::map<std::string, std::string>::const_iterator tag;

			if (this->refs->list_refs("refs/tags", local_tags) != 0) return 1;
			for (tag = local_tags.begin(); tag != local_tags.end(); ++tag)
			{
				if (tags.find(tag->first) != tags.end()) continue;
				if (this->refs->delete_ref(tag->first, found) != 0) return 1;
				if (!found) continue;
				printf("vcs_fetch_prune_line %s\n", tag->first.c_str());
				++pruned_local;
			}
		}
	}
	refs = (unsigned int)(heads.size() + tags.size());
	heads_count = (unsigned int)heads.size();
	objects = copied;
	tags_written = tags_synced;
	pruned = pruned_local;
	printf("vcs_fetch=ok remote=%s refs=%u objects=%u tags=%u pruned=%u\n", name.c_str(), refs,
		copied, tags_synced, pruned);
	(void)heads_count;
	return 0;
}

//P169: prepare one remote branch update for the url transport. The url side downloads the
//remote bundle into a temporary .code directory and hands it here, so the object copy, the
//fast-forward / force-with-lease guard, the ref lock+rename and the remote HEAD point are the
//same code as the local push; the caller only re-uploads the updated tree.
int Ccode_vcs_remote::push_prepare(const std::string &name, const std::string &branch,
	const std::string &remote_code, bool force_with_lease, unsigned int &copied,
	std::string &old_oid, std::string &new_oid, std::string &err)
{
	std::string ref_name = "refs/heads/" + branch;
	std::vector<std::string> oids;
	std::string ident_line;
	code_vcs_ident ident;
	Ccode_vcs_odb remote_odb;
	Ccode_vcs_refs remote_refs;
	std::map<std::string, char> ancestors;
	bool old_found = false;
	bool unborn = false;

	copied = 0;
	old_oid.clear();
	new_oid.clear();
	err.clear();
	if (!code_vcs_is_valid_short_ref_name("refs/heads/", branch))
	{
		err = "invalid branch name: " + branch;
		return 1;
	}
	if (!this->refs->ref_exists(ref_name))
	{
		err = "unknown branch: " + branch;
		return 1;
	}
	if (this->refs->resolve_rev(ref_name, new_oid) != 0)
	{
		err = "can not resolve branch: " + branch;
		return 1;
	}
	remote_odb.repo_dir = remote_code;
	remote_refs.repo_dir = remote_code;
	remote_refs.odb = &remote_odb;
	if (code_vcs_read_repo_ref(remote_code, ref_name, old_oid, old_found) != 0)
	{
		err = "can not read remote branch: " + branch;
		return 1;
	}
	if (force_with_lease)
	{
		std::string tracking_ref = std::string(CODE_VCS_REMOTE_REF_PREFIX) + name + "/" + branch;
		std::string lease_oid;
		bool lease_found = false;

		if (!code_vcs_is_valid_ref_name(tracking_ref) ||
			this->refs->read_ref_value(tracking_ref, lease_oid, lease_found) != 0)
		{
			err = "invalid remote-tracking ref: " + tracking_ref;
			return 1;
		}
		if (old_found != lease_found || (old_found && old_oid != lease_oid))
		{
			err = "failed to push some refs (stale info)";
			return 1;
		}
	}
	if (!force_with_lease && old_found && old_oid != new_oid)
	{
		if (this->commit->collect_ancestors(new_oid, ancestors) != 0)
		{
			err = "can not walk commit ancestry";
			return 1;
		}
		if (ancestors.find(old_oid) == ancestors.end())
		{
			err = "non-fast-forward";
			return 1;
		}
	}
	if (code_vcs_remote_collect_object(*this->odb, new_oid, oids) != 0)
	{
		err = "can not collect pushed objects";
		return 1;
	}
	if (code_vcs_remote_copy_into(*this->odb, remote_odb, oids, copied, true) != 0)
	{
		err = "can not copy pushed objects";
		return 1;
	}
	if (this->commit->read_ident("", "", ident) != 0)
	{
		err = "can not read identity";
		return 1;
	}
	ident_line = code_vcs_ident_text(ident);
	if (old_oid != new_oid)
	{
		if (remote_refs.update_ref_atomic(ref_name, new_oid, old_oid, ident_line, "push " + branch) != 0)
		{
			err = "can not update remote branch: " + branch;
			return 1;
		}
	}
	if (code_vcs_remote_head_unborn(remote_odb, remote_code, unborn) != 0)
	{
		err = "can not read remote HEAD";
		return 1;
	}
	if (unborn)
	{
		if (remote_refs.write_head_atomic("ref: " + ref_name + "\n") != 0)
		{
			err = "can not update remote HEAD";
			return 1;
		}
	}
	return 0;
}

int Ccode_vcs_remote::cmd_fetch(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string name;
	std::string url;
	std::string remote_code;
	std::map<std::string, std::string> heads;
	std::map<std::string, std::string> tags;
	std::map<std::string, std::string> tags_to_write;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> oids;
	std::string ident_line;
	code_vcs_ident ident;
	Ccode_vcs_odb remote_odb;
	unsigned int copied = 0;
	unsigned int refs = 0;
	unsigned int tags_synced = 0;
	unsigned int pruned = 0;
	bool sync_tags = false;
	bool prune = false;
	bool insecure = false;
	std::string opt_user;
	std::string opt_pass;
	int located;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--tags")
		{
			sync_tags = true;
		}
		else if (args[i] == "--prune")
		{
			prune = true;
		}
		else if (args[i] == "--insecure")
		{
			insecure = true;
		}
		else if (args[i] == "--user" || args[i] == "--password")
		{
			if (i + 1 >= args.size() || args[i + 1].empty())
			{
				code_vcs_error("missing value for option: " + args[i]);
				return 1;
			}
			if (args[i] == "--user") opt_user = args[++i];
			else opt_pass = args[++i];
		}
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			code_vcs_error("usage: fetch <remote> [--tags] [--prune]");
			return 1;
		}
		else if (name.empty())
		{
			name = args[i];
		}
		else
		{
			code_vcs_error("usage: fetch <remote> [--tags] [--prune]");
			return 1;
		}
	}
	if (name.empty())
	{
		code_vcs_error("usage: fetch <remote> [--tags] [--prune]");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (!code_vcs_is_valid_remote_name(name))
	{
		code_vcs_error("unknown remote: " + name);
		return 1;
	}
	if (this->find_remote(name, url) != 0) return 1;
	if (url.find("http://") == 0 || url.find("https://") == 0 || url.find("ftp://") == 0)
	{
		//P168: the url transport downloads the bundle and reuses fetch_import
		code_vcs_transport_options opt;

		opt.insecure = insecure;
		opt.user = opt_user;
		opt.pass = opt_pass;
		if (!opt.user.empty() && opt.pass.empty())
		{
			size_t colon = opt.user.find(':');

			if (colon != std::string::npos)
			{
				opt.pass = opt.user.substr(colon + 1);
				opt.user = opt.user.substr(0, colon);
			}
		}
		return vcs.transport.cmd_fetch_url(name, url, opt, sync_tags, prune, vcs);
	}
	{
		std::string resolved;
		std::string scheme;
		int r = code_vcs_remote_resolve_url(url, this->repo_root, resolved, scheme);
		if (r == 2)
		{
			code_vcs_error("unsupported remote url scheme: " + scheme + " (only local paths and file:// urls are supported)");
			return 1;
		}
		if (r != 0)
		{
			code_vcs_error("invalid remote url: " + url);
			return 1;
		}
		url = resolved;
	}
	located = code_vcs_remote_locate(url, remote_code);
	if (located == 1)
	{
		code_vcs_error("remote repository not found: " + url);
		return 1;
	}
	if (located != 0)
	{
		code_vcs_error("not a .code repository: " + url);
		return 1;
	}
	if (this->fetch_import(name, remote_code, sync_tags, prune, refs, copied, tags_synced,
		pruned) != 0) return 1;
	(void)refs;
	(void)copied;
	(void)tags_synced;
	(void)pruned;
	return 0;
}

//push <remote> <branch>: fast-forward only. A missing remote path is initialized as a bare
//repository first; the reachable object set is copied (existing oids skipped), then the
//remote branch ref is moved through the ref lock+rename and the remote HEAD is set to the
//branch on the first push.
//P122 adds two multi ref modes that keep the same object transport: "--all" pushes every
//local refs/heads/* ref, "--tags" every refs/tags/* ref (a lightweight tag is a commit oid,
//an annotated tag is a tag object and the walk follows its target). Both print one
//"vcs_push_ref=ok branch=<name|tag <name>> from=<old|none> to=<new>" line per accepted ref and
//finish with "vcs_push=ok remote=<name> refs=<accepted> objects=<copied>". A branch that is
//not a fast-forward and a tag that already exists with another value are refused per ref as
//"vcs_push_ref=fail ... reason=non-fast-forward"; the other refs are still pushed and the
//command exits 1 with "vcs_push=fail remote=<name> refs=<accepted> failed=<refused>". The
//single branch form keeps the P118 output line byte-identical.
//P132: the reachable objects are copied as loose files even when the remote pack already
//holds the same oid (the transport never rewrites objects.pack; the read side prefers loose),
//and the source objects may themselves come from the local pack through the store fallback.
//The copied counter therefore also counts objects that only had a packed copy on the remote.
//P133: "push <remote> <branch> --force-with-lease" guards the forced single branch update with
//the local tracking ref. The remote old value is the P130 loose+packed read and the expected
//value is refs/remotes/<remote>/<branch> (read through the same merge; no tracking value means
//the lease expects "none"). An exact match skips the non-fast-forward guard and moves the
//remote ref through the same lock+rename, printing the frozen
//"vcs_push=ok remote=<name> branch=<b> from=<old> to=<new> objects=<n>" line. Any other
//combination (remote changed, tracking missing, or the two stores disagree) is refused before
//an object or a ref is written with "vcs_error: failed to push some refs (stale info)" and
//exit 1. "--all"/"--tags" take no option: their combination with --force-with-lease is a usage
//error. Without the option the branch push stays fast-forward only.
//P136: the successful paths end by folding the remote loose object store into an existing
//remote objects.pack (code_vcs_remote_update_pack -> code_vcs_pack_merge_repo): the pushed
//objects written loose above, plus the loose copies of already packed objects, go into the
//cumulative v3 pack, the folded loose files and empty fan directories are removed and the
//summary line appends "packed=<folded loose objects>". A remote without a pack stays loose
//only and reports packed=0; a corrupt/incomplete remote pair is "remote pack update failed"
//+ exit 1 with the pushed state kept (no vcs_push=ok line). --all/--tags call it once, after
//the per ref loop and only when failed == 0.
//P170: prepare one tag ref update for the url transport (network push --tags). A remote tag
//that already exists with another value is a conflict (the local protocol refuses it the same
//way); a lightweight or annotated tag copies its reachable objects and writes refs/tags/<name>.
int Ccode_vcs_remote::push_tag_prepare(const std::string &remote_code, const std::string &tag_ref,
	unsigned int &copied, std::string &old_oid, std::string &new_oid, std::string &err)
{
	std::vector<std::string> oids;
	Ccode_vcs_odb remote_odb;
	Ccode_vcs_refs remote_refs;
	bool old_found = false;

	copied = 0;
	old_oid.clear();
	new_oid.clear();
	err.clear();
	if (!code_vcs_is_valid_ref_name(tag_ref) || tag_ref.compare(0, 10, "refs/tags/") != 0)
	{
		err = "invalid tag ref: " + tag_ref;
		return 1;
	}
	if (this->refs->resolve_rev(tag_ref, new_oid) != 0)
	{
		err = "can not resolve tag: " + tag_ref;
		return 1;
	}
	remote_odb.repo_dir = remote_code;
	remote_refs.repo_dir = remote_code;
	remote_refs.odb = &remote_odb;
	if (code_vcs_read_repo_ref(remote_code, tag_ref, old_oid, old_found) != 0)
	{
		err = "can not read remote tag: " + tag_ref;
		return 1;
	}
	if (old_found && old_oid != new_oid)
	{
		err = "tag conflict: " + tag_ref + " local=" + new_oid + " remote=" + old_oid;
		return 1;
	}
	if (code_vcs_remote_collect_object(*this->odb, new_oid, oids) != 0)
	{
		err = "can not collect tag objects";
		return 1;
	}
	if (code_vcs_remote_copy_into(*this->odb, remote_odb, oids, copied, true) != 0)
	{
		err = "can not copy tag objects";
		return 1;
	}
	if (!old_found)
	{
		if (remote_refs.create_ref_locked(tag_ref, new_oid) != 0)
		{
			err = "can not write remote tag: " + tag_ref;
			return 1;
		}
	}
	return 0;
}

int Ccode_vcs_remote::cmd_push(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string name;
	std::string branch;
	std::string url;
	std::string remote_code;
	std::string ref_name;
	std::string new_oid;
	std::string old_oid;
	bool old_found = false;
	std::string ident_line;
	std::map<std::string, char> ancestors;
	std::map<std::string, char> pushed;
	std::map<std::string, std::string> refs_map;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> oids;
	std::string err;
	code_vcs_ident ident;
	Ccode_vcs_odb remote_odb;
	Ccode_vcs_refs remote_refs;
	unsigned int copied = 0;
	unsigned long long objects = 0;
	unsigned long long packed = 0;
	unsigned int accepted = 0;
	unsigned int failed = 0;
	bool push_all = false;
	bool push_tags = false;
	bool force_with_lease = false;
	bool insecure = false;
	std::string opt_user;
	std::string opt_pass;
	int located;
	bool unborn = false;

	if (args.size() < 3 || args[1].empty() || args[1][0] == '-')
	{
		code_vcs_error("usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags");
		return 1;
	}
	name = args[1];
	if (args[2] == "--all" || args[2] == "--tags")
	{
		size_t i;

		push_all = (args[2] == "--all");
		push_tags = !push_all;
		//P170: the transport options are allowed on the multi ref forms too (network push)
		for (i = 3; i < args.size(); ++i)
		{
			if (args[i] == "--insecure")
			{
				insecure = true;
			}
			else if (args[i] == "--user" || args[i] == "--password")
			{
				if (i + 1 >= args.size() || args[i + 1].empty())
				{
					code_vcs_error("missing value for option: " + args[i]);
					return 1;
				}
				if (args[i] == "--user") opt_user = args[++i];
				else opt_pass = args[++i];
			}
			else
			{
				code_vcs_error("unknown option: " + args[i]);
				code_vcs_error("usage: push <remote> <branch> [--force-with-lease] [--insecure] [--user <u[:p]>] | push <remote> --all | push <remote> --tags");
				return 1;
			}
		}
	}
	else
	{
		size_t i;

		if (args[2].empty() || args[2][0] == '-')
		{
			code_vcs_error("usage: push <remote> <branch> [--force-with-lease] | push <remote> --all | push <remote> --tags");
			return 1;
		}
		branch = args[2];
		//P133: the only option of the branch form is the force-with-lease guard
		for (i = 3; i < args.size(); ++i)
		{
			if (args[i] == "--force-with-lease")
			{
				if (force_with_lease)
				{
					code_vcs_error("unknown option: " + args[i]);
					code_vcs_error("usage: push <remote> <branch> [--force-with-lease] [--insecure] [--user <u[:p]>] | push <remote> --all | push <remote> --tags");
					return 1;
				}
				force_with_lease = true;
			}
			else if (args[i] == "--insecure")
			{
				insecure = true;
			}
			else if (args[i] == "--user" || args[i] == "--password")
			{
				if (i + 1 >= args.size() || args[i + 1].empty())
				{
					code_vcs_error("missing value for option: " + args[i]);
					return 1;
				}
				if (args[i] == "--user") opt_user = args[++i];
				else opt_pass = args[++i];
			}
			else
			{
				code_vcs_error("unknown option: " + args[i]);
				code_vcs_error("usage: push <remote> <branch> [--force-with-lease] [--insecure] [--user <u[:p]>] | push <remote> --all | push <remote> --tags");
				return 1;
			}
		}
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (!code_vcs_is_valid_remote_name(name))
	{
		code_vcs_error("unknown remote: " + name);
		return 1;
	}
	if (!push_all && !push_tags && !code_vcs_is_valid_short_ref_name("refs/heads/", branch))
	{
		code_vcs_error("invalid branch name: " + branch);
		return 1;
	}
	if (this->find_remote(name, url) != 0) return 1;
	if (url.find("http://") == 0 || url.find("https://") == 0 || url.find("ftp://") == 0)
	{
		code_vcs_transport_options opt;

		if (push_all || push_tags)
		{
			opt.insecure = insecure;
			opt.user = opt_user;
			opt.pass = opt_pass;
			if (!opt.user.empty() && opt.pass.empty())
			{
				size_t colon = opt.user.find(':');

				if (colon != std::string::npos)
				{
					opt.pass = opt.user.substr(colon + 1);
					opt.user = opt.user.substr(0, colon);
				}
			}
			return vcs.transport.cmd_push_all_url(name, push_all, push_tags, opt, url, vcs);
		}
		opt.insecure = insecure;
		opt.user = opt_user;
		opt.pass = opt_pass;
		if (!opt.user.empty() && opt.pass.empty())
		{
			size_t colon = opt.user.find(':');

			if (colon != std::string::npos)
			{
				opt.pass = opt.user.substr(colon + 1);
				opt.user = opt.user.substr(0, colon);
			}
		}
		return vcs.transport.cmd_push_url(name, branch, force_with_lease, opt, url, vcs);
	}
	if (insecure || !opt_user.empty() || !opt_pass.empty())
	{
		code_vcs_error("--insecure/--user/--password apply to http(s)/ftp remotes only");
		return 1;
	}
	{
		std::string resolved;
		std::string scheme;
		int r = code_vcs_remote_resolve_url(url, this->repo_root, resolved, scheme);
		if (r == 2)
		{
			code_vcs_error("unsupported remote url scheme: " + scheme + " (only local paths and file:// urls are supported)");
			return 1;
		}
		if (r != 0)
		{
			code_vcs_error("invalid remote url: " + url);
			return 1;
		}
		url = resolved;
	}
	located = code_vcs_remote_locate(url, remote_code);
	if (located == 1)
	{
		if (url.size() > CODE_VCS_MAX_PATH - 32)
		{
			code_vcs_error("invalid remote path");
			return 1;
		}
		if (code_vcs_init_bare_repo(url, err) != 0)
		{
			code_vcs_error(err);
			return 1;
		}
		remote_code = code_vcs_join(url, ".code");
		printf("vcs_push_init=bare path=%s\n", url.c_str());
	}
	else if (located != 0)
	{
		code_vcs_error("not a .code repository: " + url);
		return 1;
	}
	remote_odb.repo_dir = remote_code;
	remote_refs.repo_dir = remote_code;
	remote_refs.odb = &remote_odb;
	if (push_all || push_tags)
	{
		std::string prefix = push_all ? "refs/heads/" : "refs/tags/";
		std::string head_pick;

		if (this->refs->list_refs(push_all ? "refs/heads" : "refs/tags", refs_map) != 0) return 1;
		if (refs_map.empty())
		{
			code_vcs_error(push_all ? "no local branches to push" : "no local tags to push");
			return 1;
		}
		if (this->commit->read_ident("", "", ident) != 0) return 1;
		ident_line = code_vcs_ident_text(ident);
		for (it = refs_map.begin(); it != refs_map.end(); ++it)
		{
			std::string push_ref = it->first;
			std::string short_name = it->first.substr(prefix.size());
			std::string display = push_all ? short_name : ("tag " + short_name);
			std::string new_sha = it->second;
			std::string old_sha;
			bool old_found = false;
			bool rejected = false;

			//P130: the old remote value comes from the shared loose+packed read; reading a
			//packed-only ref as "none" used to skip the non-fast-forward/tag checks below
			if (code_vcs_read_repo_ref(remote_code, push_ref, old_sha, old_found) != 0)
			{
				return 1;
			}
			if (old_found && old_sha != new_sha)
			{
				if (push_all)
				{
					//fast-forward means the remote oid is still an ancestor of the pushed commit
					if (this->commit->collect_ancestors(new_sha, ancestors) != 0) return 1;
					if (ancestors.find(old_sha) == ancestors.end()) rejected = true;
				}
				else
				{
					rejected = true;//a tag is immutable: an existing different value is refused
				}
			}
			if (rejected)
			{
				++failed;
				printf("vcs_push_ref=fail branch=%s from=%s to=%s reason=non-fast-forward\n",
					display.c_str(), old_sha.c_str(), new_sha.c_str());
				continue;
			}
			if (code_vcs_remote_collect_object(*this->odb, new_sha, oids) != 0) return 1;
			if (code_vcs_remote_copy_into(*this->odb, remote_odb, oids, copied, true) != 0)
			{
				return 1;
			}
			objects += (unsigned long long)copied;
			if (old_sha != new_sha)
			{
				if (push_all)
				{
					if (remote_refs.update_ref_atomic(push_ref, new_sha, old_sha, ident_line,
						"push " + short_name) != 0) return 1;
				}
				else
				{
					//tags are created like the local "tag" command does: no reflog
					if (remote_refs.create_ref_locked(push_ref, new_sha) != 0) return 1;
				}
			}
			pushed[push_ref] = 1;
			if (head_pick.empty()) head_pick = push_ref;
			++accepted;
			printf("vcs_push_ref=ok branch=%s from=%s to=%s\n", display.c_str(),
				old_sha.empty() ? "none" : old_sha.c_str(), new_sha.c_str());
		}
		//the first push to an empty remote points its HEAD at the pushed branch (master wins
		//when it is among the pushed refs, exactly like a plain push of that branch)
		if (push_all && accepted > 0)
		{
			if (code_vcs_remote_head_unborn(remote_odb, remote_code, unborn) != 0) return 1;
			if (unborn)
			{
				if (pushed.find("refs/heads/master") != pushed.end())
				{
					head_pick = "refs/heads/master";
				}
				if (remote_refs.write_head_atomic("ref: " + head_pick + "\n") != 0) return 1;
			}
		}
		if (failed > 0)
		{
			printf("vcs_push=fail remote=%s refs=%u failed=%u\n", name.c_str(), accepted, failed);
			return 1;
		}
		//P136: only a fully accepted push folds the remote loose store into its pack; a run
		//with a refused ref keeps the copied objects loose and reports the ref failure first
		if (code_vcs_remote_update_pack(remote_code, packed) != 0) return 1;
		printf("vcs_push=ok remote=%s refs=%u objects=%llu packed=%llu\n", name.c_str(), accepted,
			objects, packed);
		return 0;
	}
	ref_name = "refs/heads/" + branch;
	if (!this->refs->ref_exists(ref_name))
	{
		code_vcs_error("unknown branch: " + branch);
		return 1;
	}
	if (this->refs->resolve_rev(ref_name, new_oid) != 0) return 1;
	//P130: shared loose+packed read of the remote branch; this is the value the
	//non-fast-forward guard below compares against, so it must not be loose-only
	if (code_vcs_read_repo_ref(remote_code, ref_name, old_oid, old_found) != 0) return 1;
	//P133: --force-with-lease expects the remote old value to equal the local tracking ref
	//refs/remotes/<remote>/<branch> (no tracking ref = a lease on "none"). The comparison runs
	//before the object copy and the ref write, so a stale lease leaves the remote untouched.
	//A match skips the non-fast-forward guard and allows the forced update below.
	if (force_with_lease)
	{
		std::string tracking_ref = std::string(CODE_VCS_REMOTE_REF_PREFIX) + name + "/" + branch;
		std::string lease_oid;
		bool lease_found = false;

		if (!code_vcs_is_valid_ref_name(tracking_ref))
		{
			code_vcs_error("invalid remote-tracking ref: " + tracking_ref);
			return 1;
		}
		if (this->refs->read_ref_value(tracking_ref, lease_oid, lease_found) != 0) return 1;
		if (old_found != lease_found || (old_found && old_oid != lease_oid))
		{
			code_vcs_error("failed to push some refs (stale info)");
			return 1;
		}
	}
	if (!force_with_lease && old_found && old_oid != new_oid)
	{
		//fast-forward means the remote oid is still an ancestor of the pushed commit
		if (this->commit->collect_ancestors(new_oid, ancestors) != 0) return 1;
		if (ancestors.find(old_oid) == ancestors.end())
		{
			code_vcs_error("non-fast-forward");
			return 1;
		}
	}
	if (code_vcs_remote_collect_object(*this->odb, new_oid, oids) != 0) return 1;
	if (code_vcs_remote_copy_into(*this->odb, remote_odb, oids, copied, true) != 0) return 1;
	if (this->commit->read_ident("", "", ident) != 0) return 1;
	ident_line = code_vcs_ident_text(ident);
	if (old_oid != new_oid)
	{
		if (remote_refs.update_ref_atomic(ref_name, new_oid, old_oid, ident_line,
			"push " + branch) != 0) return 1;
	}
	if (code_vcs_remote_head_unborn(remote_odb, remote_code, unborn) != 0) return 1;
	if (unborn)
	{
		if (remote_refs.write_head_atomic("ref: " + ref_name + "\n") != 0) return 1;
	}
	//P136: the remote ref/HEAD is already moved; folding the remote loose store into an
	//existing pack is the last step, so a pack failure leaves that state in place and exits 1
	if (code_vcs_remote_update_pack(remote_code, packed) != 0) return 1;
	printf("vcs_push=ok remote=%s branch=%s from=%s to=%s objects=%u packed=%llu\n",
		name.c_str(), branch.c_str(), old_oid.empty() ? "none" : old_oid.c_str(),
		new_oid.c_str(), copied, packed);
	return 0;
}

//clone <path> <dir>: create the target skeleton, copy every object and refs/heads/*, copy a
//valid HEAD (fallback: master, else the only branch), then materialize the HEAD tree into
//the new work tree and rewrite the target .code/index
int Ccode_vcs_remote::cmd_clone(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string source;
	std::string target;
	std::string src_code;
	std::string err;
	std::string head_text;
	std::string chosen_head;
	std::map<std::string, std::string> heads;
	std::map<std::string, std::string>::const_iterator it;
	std::map<std::string, std::string> empty_files;
	std::map<std::string, std::string> files;
	std::vector<std::string> oids;
	std::vector<std::string> names;
	std::vector<int> is_dir;
	Ccode_vcs_odb src_odb;
	Ccode_vcs_refs src_refs;
	unsigned int copied = 0;
	unsigned int refs = 0;
	int located;

	{
		std::size_t di;

		//P166/P167: the url transport (http/https/ftp and its --insecure/--user/--password
		//options) is delegated before the local path argument rules, so an option may precede
		//the url
		for (di = 1; di < args.size(); ++di)
		{
			const std::string &item = args[di];

			if (item.find("http://") == 0 || item.find("https://") == 0 || item.find("ftp://") == 0 ||
				item == "--insecure" || item == "--user" || item == "--password")
			{
				return vcs.transport.cmd_clone_url(args, vcs);
			}
		}
	}
	if (args.size() != 3 || args[1].empty() || args[2].empty())
	{
		code_vcs_error("usage: clone <path> <dir>");
		return 1;
	}
	if (args[1][0] == '-' || args[2][0] == '-')
	{
		code_vcs_error("unknown option: " + (args[1][0] == '-' ? args[1] : args[2]));
		return 1;
	}
	source = args[1];
	{
		std::string resolved;
		std::string scheme;
		int r = code_vcs_remote_resolve_url(source, this->cwd, resolved, scheme);
		if (r == 2)
		{
			code_vcs_error("unsupported remote url scheme: " + scheme + " (only local paths and file:// urls are supported)");
			return 1;
		}
		if (r != 0)
		{
			code_vcs_error("invalid remote url: " + args[1]);
			return 1;
		}
		source = resolved;
	}
	located = code_vcs_remote_locate(source, src_code);
	if (located == 1)
	{
		code_vcs_error("source repository not found: " + source);
		return 1;
	}
	if (located != 0)
	{
		code_vcs_error("not a .code repository: " + source);
		return 1;
	}
	target = args[2];
	if (!code_vcs_is_abs(target)) target = code_vcs_join(this->cwd, target);
	target = code_vcs_normalize(target);
	if (code_vcs_file_exists(target))
	{
		code_vcs_error("destination exists: " + target);
		return 1;
	}
	if (code_vcs_dir_exists(target))
	{
		if (code_vcs_list_dir(target, names, is_dir) != 0)
		{
			code_vcs_error("can not open destination: " + target);
			return 1;
		}
		if (!names.empty())
		{
			code_vcs_error("destination directory not empty: " + target);
			return 1;
		}
	}
	if (code_vcs_init_bare_repo(target, err) != 0)
	{
		code_vcs_error(err);
		return 1;
	}
	//from here on the new work tree is the local repository
	vcs.repo_root = target;
	vcs.repo_dir = code_vcs_join(target, ".code");
	vcs.sync_repo();
	src_odb.repo_dir = src_code;
	src_refs.repo_dir = src_code;
	src_refs.odb = &src_odb;
	if (src_refs.list_refs("refs/heads", heads) != 0) return 1;
	if (code_vcs_remote_scan_objects(src_odb, src_code, oids) != 0) return 1;
	if (code_vcs_remote_copy_into(src_odb, *this->odb, oids, copied, false) != 0) return 1;
	for (it = heads.begin(); it != heads.end(); ++it)
	{
		std::string branch = it->first.substr(strlen("refs/heads/"));

		if (this->refs->create_ref_locked("refs/heads/" + branch, it->second) != 0) return 1;
		++refs;
	}
	//HEAD: keep the source HEAD when it points at a copied branch (or a copied commit);
	//otherwise fall back to master / the first branch so a fresh clone is never unborn
	if (src_odb.read_text(code_vcs_join(src_code, "HEAD"), head_text, CODE_VCS_MAX_REF) == 0)
	{
		code_vcs_trim(head_text);
		if (head_text.size() >= 4 && head_text.compare(0, 4, "ref:") == 0)
		{
			std::string ref = head_text.substr(4);

			code_vcs_trim(ref);
			if (code_vcs_is_valid_ref_name(ref) &&
				code_vcs_file_exists(code_vcs_join(vcs.repo_dir, ref)))
			{
				chosen_head = "ref: " + ref + "\n";
			}
		}
		else if (code_vcs_is_sha(head_text) && this->odb->has_object(code_vcs_lower(head_text)))
		{
			chosen_head = code_vcs_lower(head_text) + "\n";
		}
	}
	if (chosen_head.empty() && !heads.empty())
	{
		std::string pick = "refs/heads/master";

		if (heads.find(pick) == heads.end()) pick = heads.begin()->first;
		chosen_head = "ref: " + pick + "\n";
	}
	if (!chosen_head.empty())
	{
		if (this->refs->write_head_atomic(chosen_head) != 0) return 1;
	}
	if (this->refs->head_tree_files(files) != 0) return 1;
	if (code_vcs_filter_tree_files(files) != 0) return 1;
	if (this->tree->materialize_files(empty_files, files) != 0) return 1;
	printf("vcs_clone=ok from=%s to=%s refs=%u objects=%u files=%llu\n",
		source.c_str(), target.c_str(), refs, copied, (unsigned long long)files.size());
	return 0;
}

}

#ifndef CODE_VCS_REMOTE_TEST
#define CODE_VCS_REMOTE_TEST 0//1
#endif

#if CODE_VCS_REMOTE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
