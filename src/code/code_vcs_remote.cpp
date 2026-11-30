#include "code_vcs_remote.h"
#include "code_vcs.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

//Ccode_vcs_remote (P118): local path "remote" protocol of the vcs engine. The transport is
//the native repository layout itself: a remote is a local directory whose .code holds the
//same objects/refs files as the local repository, so fetch/push/clone only copy raw object
//files (verifying each content address) and write ref files through the ref lock+rename.
//Everything here is best effort for one writer: the lock file serializes the ref rename, but
//the old remote oid is read before the copy and is not re-checked under the lock (no CAS).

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
//object transport helpers (raw object files of the native format)
//------------------------------------------------------------------------------

//every object file of a .code repository: <code>/objects/<2 hex>/<62 hex>. Packfiles and
//temporary files are not part of the native format and are skipped.
static int code_vcs_remote_scan_objects(const std::string &code_dir, std::vector<std::string> &oids)
{
	std::string objects = code_vcs_join(code_dir, "objects");
	std::vector<std::string> fans;
	std::vector<int> fan_dir;
	size_t i;

	oids.clear();
	if (!code_vcs_dir_exists(objects))
	{
		code_vcs_error("no object store: " + objects);
		return 1;
	}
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
	std::sort(oids.begin(), oids.end());
	return 0;
}

//copy the listed objects that the target store lacks; every copied object is re-hashed and
//must keep its name, so a corrupted remote object is an error instead of a silent overwrite
static int code_vcs_remote_copy_into(Ccode_vcs_odb &from_odb, Ccode_vcs_odb &to_odb,
	const std::vector<std::string> &oids, unsigned int &copied)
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
		if (to_odb.has_object(oid)) continue;//content address: the bytes are already there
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

//collect every commit/tree/blob object reachable from one commit: the commit chain (all
//parents), every tree of those commits and every blob/subtree below them. The walk is
//iterative and guarded by CODE_VCS_REMOTE_MAX_OBJECTS; an unreadable object is an error
//(a push must never leave the remote branch pointing at a partial object set).
static int code_vcs_remote_collect_commit(Ccode_vcs_odb &odb, const std::string &commit_oid,
	std::vector<std::string> &oids)
{
	std::vector<std::string> queue;
	std::map<std::string, char> seen;
	size_t head = 0;

	oids.clear();
	if (!code_vcs_is_sha(commit_oid))
	{
		code_vcs_error("invalid commit object name: " + commit_oid);
		return 1;
	}
	queue.push_back(commit_oid);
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
		else if (type != "blob")
		{
			code_vcs_error("unsupported object type to push: " + type);
			return 1;
		}
	}
	return 0;
}

//a remote HEAD is "first" when the file is missing, unreadable as a ref, or its target ref
//does not exist yet: only then does push move it to the first pushed branch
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

		code_vcs_trim(target);
		if (!code_vcs_is_valid_ref_name(target) ||
			!code_vcs_file_exists(code_vcs_join(remote_code, target)))
		{
			unborn = true;
		}
		return 0;
	}
	if (!code_vcs_is_sha(text)) unborn = true;
	return 0;
}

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
		if (!code_vcs_is_abs(path)) path = code_vcs_join(this->cwd, path);
		path = code_vcs_normalize(path);//store a stable absolute local path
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

//fetch <remote>: copy the remote object store (verifying every content address), then move
//refs/remotes/<name>/<branch> for each remote refs/heads/*; refs/tags/* are read and counted
//but not stored as refs (the native layout has no remote tag namespace yet)
int Ccode_vcs_remote::cmd_fetch(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string name;
	std::string url;
	std::string root;
	std::string remote_code;
	std::map<std::string, std::string> heads;
	std::map<std::string, std::string> tags;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> oids;
	std::string ident_line;
	code_vcs_ident ident;
	Ccode_vcs_odb remote_odb;
	Ccode_vcs_refs remote_refs;
	unsigned int copied = 0;
	unsigned int refs = 0;
	int located;

	if (args.size() != 2 || args[1].empty() || args[1][0] == '-')
	{
		code_vcs_error("usage: fetch <remote>");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	name = args[1];
	if (!code_vcs_is_valid_remote_name(name))
	{
		code_vcs_error("unknown remote: " + name);
		return 1;
	}
	if (this->find_remote(name, url) != 0) return 1;
	if (!code_vcs_is_abs(url)) url = code_vcs_join(this->repo_root, url);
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
	remote_odb.repo_dir = remote_code;
	remote_refs.repo_dir = remote_code;
	remote_refs.odb = &remote_odb;
	if (remote_refs.list_refs("refs/heads", heads) != 0) return 1;
	if (remote_refs.list_refs("refs/tags", tags) != 0) return 1;
	if (code_vcs_remote_scan_objects(remote_code, oids) != 0) return 1;
	if (code_vcs_remote_copy_into(remote_odb, *this->odb, oids, copied) != 0) return 1;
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
	refs = (unsigned int)(heads.size() + tags.size());
	printf("vcs_fetch=ok remote=%s refs=%u objects=%u\n", name.c_str(), refs, copied);
	return 0;
}

//push <remote> <branch>: fast-forward only. A missing remote path is initialized as a bare
//repository first; the reachable object set is copied (existing oids skipped), then the
//remote branch ref is moved through the ref lock+rename and the remote HEAD is set to the
//branch on the first push.
int Ccode_vcs_remote::cmd_push(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string name;
	std::string branch;
	std::string url;
	std::string root;
	std::string remote_code;
	std::string ref_name;
	std::string new_oid;
	std::string old_oid;
	std::string ident_line;
	std::map<std::string, char> ancestors;
	std::vector<std::string> oids;
	std::string err;
	code_vcs_ident ident;
	Ccode_vcs_odb remote_odb;
	Ccode_vcs_refs remote_refs;
	unsigned int copied = 0;
	int located;
	bool unborn = false;

	if (args.size() != 3 || args[1].empty() || args[2].empty() ||
		args[1][0] == '-' || args[2][0] == '-')
	{
		code_vcs_error("usage: push <remote> <branch>");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	name = args[1];
	branch = args[2];
	if (!code_vcs_is_valid_remote_name(name))
	{
		code_vcs_error("unknown remote: " + name);
		return 1;
	}
	if (!code_vcs_is_valid_short_ref_name("refs/heads/", branch))
	{
		code_vcs_error("invalid branch name: " + branch);
		return 1;
	}
	if (this->find_remote(name, url) != 0) return 1;
	if (!code_vcs_is_abs(url)) url = code_vcs_join(this->repo_root, url);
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
	ref_name = "refs/heads/" + branch;
	if (!this->refs->ref_exists(ref_name))
	{
		code_vcs_error("unknown branch: " + branch);
		return 1;
	}
	if (this->refs->resolve_rev(ref_name, new_oid) != 0) return 1;
	remote_odb.repo_dir = remote_code;
	remote_refs.repo_dir = remote_code;
	remote_refs.odb = &remote_odb;
	if (code_vcs_file_exists(code_vcs_join(remote_code, ref_name)))
	{
		std::string old_text;

		if (remote_odb.read_text(code_vcs_join(remote_code, ref_name), old_text,
			CODE_VCS_MAX_REF) != 0)
		{
			code_vcs_error("can not read remote branch: " + branch);
			return 1;
		}
		code_vcs_trim(old_text);
		if (!code_vcs_is_sha(old_text))
		{
			code_vcs_error("invalid remote branch value: " + branch);
			return 1;
		}
		old_oid = code_vcs_lower(old_text);
	}
	if (!old_oid.empty() && old_oid != new_oid)
	{
		//fast-forward means the remote oid is still an ancestor of the pushed commit
		if (this->commit->collect_ancestors(new_oid, ancestors) != 0) return 1;
		if (ancestors.find(old_oid) == ancestors.end())
		{
			code_vcs_error("non-fast-forward");
			return 1;
		}
	}
	if (code_vcs_remote_collect_commit(*this->odb, new_oid, oids) != 0) return 1;
	if (code_vcs_remote_copy_into(*this->odb, remote_odb, oids, copied) != 0) return 1;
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
	printf("vcs_push=ok remote=%s branch=%s from=%s to=%s objects=%u\n",
		name.c_str(), branch.c_str(), old_oid.empty() ? "none" : old_oid.c_str(),
		new_oid.c_str(), copied);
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
	if (!code_vcs_is_abs(source)) source = code_vcs_join(this->cwd, source);
	source = code_vcs_normalize(source);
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
	if (code_vcs_remote_scan_objects(src_code, oids) != 0) return 1;
	if (code_vcs_remote_copy_into(src_odb, *this->odb, oids, copied) != 0) return 1;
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
