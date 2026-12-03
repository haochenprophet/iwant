#include "code_vcs_tree.h"
#include "code_vcs.h"
#include "code_vcs_commit.h"//code_vcs_merge_in_progress: checkout refuses during a merge
#include "code_vcs_submodule.h"//code_vcs_is_gitlink_oid: P146 gitlink placeholder test (P147)

#include <algorithm>
#include <stdio.h>
#include <string.h>

//Ccode_vcs_tree (P115): tree object serialization and the flat tree <-> index <-> work tree
//materialization layer, split out of Ccode_vcs. The object bytes are still written by
//Ccode_vcs_odb; this worker only builds payloads, walks the work tree and rewrites the index.

namespace n_code_vcs {

namespace {

	//P147: stage 0 mode map of <repo>/.code/index (the DIRC 0160000 mode word marks a gitlink;
	//the text L1 index has no mode and its gitlinks are recognized by the P146 placeholder
	//object name instead). Same reader as the status worker; a missing index is empty.
	int code_vcs_tree_load_index_modes(Ccode_vcs_index &index, const std::string &repo_dir,
		std::map<std::string, unsigned int> &modes)
	{
		std::string path = code_vcs_join(repo_dir, "index");
		std::vector<code_vcs_index_entry> entries;
		std::string source;
		size_t i;

		modes.clear();
		if (!code_vcs_file_exists(path)) return 0;
		if (index.read_index(path, entries, source) != 0) return 1;
		for (i = 0; i < entries.size(); ++i)
		{
			if (entries[i].stage != 0) continue;
			modes[entries[i].path] = entries[i].mode;
		}
		return 0;
	}

	//P148: stage 0 gitlink paths of <repo>/.code/index, the set add must never enter: the
	//DIRC 0160000 mode word or the P146 placeholder object name marks a submodule (the same
	//two tests the status and checkout workers use). A missing index is an empty set; the
	//caller reads it once per add so a recursive walk never re-reads the index per directory.
	int code_vcs_tree_load_add_gitlinks(Ccode_vcs_index &index, const std::string &repo_dir,
		std::map<std::string, std::string> &gitlinks)
	{
		std::string path = code_vcs_join(repo_dir, "index");
		std::vector<code_vcs_index_entry> entries;
		std::string source;
		size_t i;

		gitlinks.clear();
		if (!code_vcs_file_exists(path)) return 0;
		if (index.read_index(path, entries, source) != 0) return 1;
		for (i = 0; i < entries.size(); ++i)
		{
			if (entries[i].stage != 0) continue;
			if (entries[i].mode == 0160000u || code_vcs_is_gitlink_oid(entries[i].oid))
			{
				gitlinks[entries[i].path] = entries[i].oid;
			}
		}
		return 0;
	}

}

Ccode_vcs_tree::Ccode_vcs_tree()
{
	this->my_init();
}

Ccode_vcs_tree::~Ccode_vcs_tree()
{
}

int Ccode_vcs_tree::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_tree";
	this->alias = "code_vcs_tree";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb = nullptr;
	this->refs = nullptr;
	this->index = nullptr;
	return 0;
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
bool code_vcs_path_split(const std::string &path, std::vector<std::string> &parts)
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
bool code_vcs_is_repo_internal_path(const std::string &path)
{
	return path == ".code" || (path.size() > 6 && path.compare(0, 6, ".code/") == 0);
}

//a tree-entry path is only safe for checkout when it splits into valid components and does
//not smuggle a native separator into a name (tree names are raw bytes; '/' was already
//rejected by flatten_tree, a backslash matters on Windows)
bool code_vcs_is_safe_worktree_path(const std::string &path)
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
bool code_vcs_is_checkout_skipped_path(const std::string &path)
{
	return code_vcs_is_repo_internal_path(path) || !code_vcs_is_safe_worktree_path(path);
}

//prepare a flattened tree file map for materialization: never write .code internals and
//refuse a tree name that would escape the work tree (e.g. '\\' smuggled into a name)
int code_vcs_filter_tree_files(std::map<std::string, std::string> &files)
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

//read .code/index into a flat path -> blob map. The native L1 text index is parsed
//line by line; after a P113 conflict the file is a binary DIRC v2 whose stage 1/2/3
//entries carry no work-tree state, so only stage 0 entries enter the flat map and the
//other commands keep working (a conflicted path simply looks absent from the index).
int Ccode_vcs_tree::load_index(std::map<std::string, std::string> &index)
{
	std::string path = code_vcs_join(this->repo_dir, "index");
	std::vector<unsigned char> data;
	std::string text;
	size_t pos = 0;
	unsigned int line_no = 0;

	index.clear();
	if (!code_vcs_file_exists(path)) return 0;//missing index means empty index
	if (this->odb->read_file(path, data, CODE_VCS_MAX_FILE) != 0)
	{
		code_vcs_error("can not read index: " + path);
		return 1;
	}
	if (data.size() >= 4 && data[0] == 'D' && data[1] == 'I' && data[2] == 'R' &&
		data[3] == 'C')
	{
		std::vector<code_vcs_index_entry> entries;
		size_t k;

		if (this->index->read_binary_index(data, entries) != 0) return 1;
		for (k = 0; k < entries.size(); ++k)
		{
			if (entries[k].stage != 0) continue;
			index[entries[k].path] = code_vcs_lower(entries[k].oid);
		}
		return 0;
	}
	if (!data.empty()) text.assign((const char *)&data[0], data.size());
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

int Ccode_vcs_tree::save_index(const std::map<std::string, std::string> &index)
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

int Ccode_vcs_tree::rel_from_root(const std::string &path, std::string &rel)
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

//flat path -> blob map (index or a merged tree) into the nested in-memory tree
int Ccode_vcs_tree::build_files_tree(const std::map<std::string, std::string> &files,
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

int Ccode_vcs_tree::build_index_tree(code_vcs_tree_node &root, size_t &files)
{
	std::map<std::string, std::string> index;

	files = 0;
	if (this->load_index(index) != 0) return 1;
	return this->build_files_tree(index, root, files);
}

int Ccode_vcs_tree::write_tree_node(code_vcs_tree_node &node, size_t &trees, std::string &oid)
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
	if (this->odb->write_object("tree", payload, oid) != 0) return 1;
	++trees;
	return 0;
}

int Ccode_vcs_tree::write_index_tree(std::string &oid, size_t &files)
{
	code_vcs_tree_node root;
	size_t trees = 0;

	files = 0;
	if (this->build_index_tree(root, files) != 0) return 1;
	return this->write_tree_node(root, trees, oid);
}

//write the tree objects of an arbitrary flat file map (used by merge, which never
//touches .code/index before the merge is known to be clean)
int Ccode_vcs_tree::write_files_tree(const std::map<std::string, std::string> &files,
	std::string &oid, size_t &count)
{
	code_vcs_tree_node root;
	size_t trees = 0;

	oid.clear();
	count = 0;
	if (this->build_files_tree(files, root, count) != 0) return 1;
	return this->write_tree_node(root, trees, oid);
}

int Ccode_vcs_tree::add_file(const std::string &full, const std::string &rel,
	std::map<std::string, std::string> &changes)
{
	std::map<std::string, std::string> gitlinks;
	std::map<std::string, std::string>::const_iterator gi;

	/*P152: an explicit file below a registered gitlink path is skipped, so add
	  never stages submodule contents; check runs before any read/hash work.*/
	if (code_vcs_tree_load_add_gitlinks(*this->index, this->repo_dir, gitlinks) != 0) return 1;
	for (gi = gitlinks.begin(); gi != gitlinks.end(); ++gi)
	{
		if (rel == gi->first) return 0;
		if (rel.size() > gi->first.size() && rel.compare(0, gi->first.size() + 1, gi->first + "/") == 0) return 0;
	}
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
	ret = this->odb->read_file(full, payload, CODE_VCS_MAX_FILE);
	if (ret == 1) return 2;//2: oversized, the caller decides skip (walk) or error (explicit add)
	if (ret != 0)
	{
		code_vcs_error("can not read file: " + rel);
		return 1;
	}
	if (this->odb->build_object("blob", payload, blob) != 0 || this->odb->hash_blob(blob, sha) != 0) return 1;
	if (this->odb->store_object(sha, blob) != 0) return 1;
	changes[rel] = sha;
	return 0;
}

//P148: recursive half of walk_add. A path in the index gitlink set is never entered: no
//directory is listed, no file below it is hashed or staged and no error is raised, so a
//registered submodule (mode 160000) is left exactly as the index describes it.
static int code_vcs_tree_walk_add(Ccode_vcs_tree &tree, const std::string &dir,
	const std::string &rel, int depth, const std::map<std::string, std::string> &gitlinks,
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
			{
				std::vector<std::string> innerNames;
				std::vector<int> innerIsDir;
				bool nested = false;
				size_t k;

				bool hasHead = false;
				bool hasObjects = false;
				bool hasRefs = false;

				if (code_vcs_list_dir(full, innerNames, innerIsDir) == 0)
				{
					for (k = 0; k < innerNames.size(); ++k)
					{
						if (innerNames[k] == ".git" || innerNames[k] == ".code") { nested = true; break; }
						if (innerNames[k] == "HEAD") hasHead = true;
						if (innerNames[k] == "objects") hasObjects = true;
						if (innerNames[k] == "refs") hasRefs = true;
					}
				}
				if (hasHead && hasObjects && hasRefs) nested = true;//P155: bare repository layout
				if (nested) continue;//P154/P155: nested repository, never staged
			}
			if (gitlinks.find(child_rel) != gitlinks.end()) continue;//P148: gitlink, never entered
			if (code_vcs_tree_walk_add(tree, full, child_rel, depth + 1, gitlinks, changes) != 0) return 1;
		}
		else
		{
			int add_ret = tree.add_file(full, child_rel, changes);

			if (add_ret == 2)
			{
				//P172: a directory add never aborts on one oversized file; it is
				//skipped exactly like the status/commit walk (walk_worktree), so
				//"add ." still stages every other path.
				code_vcs_warn("file too large, skipped: " + child_rel);
				continue;
			}
			if (add_ret != 0) return 1;
		}
	}
	return 0;
}

//P148: "add <path>..." never stages a gitlink (submodule) directory. The stage 0 index is
//read once for the DIRC 0160000 mode words and the P146 placeholder names; "add <gitlink
//path>" itself is a silent skip (exit 0, "vcs_add=ok added=0", no error - the same skip
//checkout materialization uses, so the placeholder entry stays in .code/index) and the
//recursive walk never enters one, so "add ." cannot stage a submodule's own files.
//Every other path keeps the frozen "vcs_add_line <oid> <path>"/"vcs_add=ok added=N" output.
int Ccode_vcs_tree::walk_add(const std::string &dir, const std::string &rel, int depth,
	std::map<std::string, std::string> &changes)
{
	std::map<std::string, std::string> gitlinks;

	if (code_vcs_tree_load_add_gitlinks(*this->index, this->repo_dir, gitlinks) != 0) return 1;
	if (!rel.empty() && gitlinks.find(rel) != gitlinks.end()) return 0;//P148: "add sub" is a silent skip
	return code_vcs_tree_walk_add(*this, dir, rel, depth, gitlinks, changes);
}

//hash every work tree file (never .code, never symlinks): rel path -> blob sha;
//a file whose content can not be hashed stays present with an empty sha
int Ccode_vcs_tree::walk_worktree(const std::string &dir, const std::string &rel, int depth,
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
		ret = this->odb->hash_file_blob(full, sha);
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

//a checkout must never lose local work: staged changes (HEAD tree vs index), unstaged changes
//(index vs work tree) and untracked files that the target tree would overwrite are all dirty.
//P147: a gitlink path (index mode 0160000 or the P146 placeholder object name) is never
//compared on the work tree side and an uninitialized submodule directory is not dirty, so a
//checkout that skips the gitlink materialization is not refused by the submodule itself.
int Ccode_vcs_tree::checkout_dirty(const std::map<std::string, std::string> &target_files, bool &dirty)
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	std::map<std::string, unsigned int> index_modes;
	std::map<std::string, std::string> gitlinks;
	std::map<std::string, std::string>::const_iterator it;

	dirty = false;
	if (this->load_index(index) != 0) return 1;
	if (code_vcs_tree_load_index_modes(*this->index, this->repo_dir, index_modes) != 0) return 1;
	if (this->refs->head_tree_files(head) != 0) return 1;
	if (this->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
	for (it = index.begin(); it != index.end(); ++it)
	{
		std::map<std::string, unsigned int>::const_iterator mi = index_modes.find(it->first);

		if ((mi != index_modes.end() && mi->second == 0160000u) ||
			code_vcs_is_gitlink_oid(it->second))
		{
			gitlinks[it->first] = it->second;
		}
	}
	for (it = head.begin(); it != head.end(); ++it)
	{
		if (code_vcs_is_gitlink_oid(it->second)) gitlinks[it->first] = it->second;
	}
	for (it = index.begin(); it != index.end(); ++it)
	{
		std::map<std::string, std::string>::const_iterator hi;

		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		if (gitlinks.find(it->first) != gitlinks.end()) continue;
		hi = head.find(it->first);
		if (hi == head.end() || code_vcs_lower(hi->second) != code_vcs_lower(it->second)) dirty = true;
	}
	for (it = head.begin(); it != head.end(); ++it)
	{
		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		if (gitlinks.find(it->first) != gitlinks.end()) continue;
		if (index.find(it->first) == index.end()) dirty = true;
	}
	for (it = index.begin(); it != index.end(); ++it)
	{
		std::map<std::string, std::string>::const_iterator wi;

		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		if (gitlinks.find(it->first) != gitlinks.end()) continue;
		wi = worktree.find(it->first);
		if (wi == worktree.end()) dirty = true;
		else if (wi->second.empty() || code_vcs_lower(wi->second) != code_vcs_lower(it->second)) dirty = true;
	}
	for (it = worktree.begin(); it != worktree.end(); ++it)
	{
		std::map<std::string, std::string>::const_iterator ti;

		if (index.find(it->first) != index.end()) continue;
		if (head.find(it->first) != head.end()) continue;
		ti = target_files.find(it->first);
		if (ti == target_files.end()) continue;
		if (code_vcs_is_gitlink_oid(ti->second)) continue;//a gitlink target is never materialized
		dirty = true;
	}
	return 0;
}

//write one work-tree file from a blob payload: same-directory temporary + atomic rename
int Ccode_vcs_tree::write_worktree_file(const std::string &full, const std::vector<unsigned char> &payload)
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
//afterwards so a failed materialization leaves the old ref in place.
//P147: a gitlink target (P146 placeholder object name) has no blob in this repository and is
//not materialized - no directory or file is created, no error is raised, and only its
//placeholder line is written to .code/index; a gitlink entry that leaves the tree is never
//deleted from the work tree either, so a user file at that path is safe. checkout, reset
//--hard and clone all reach this function, so they share the skip.
int Ccode_vcs_tree::materialize_files(const std::map<std::string, std::string> &old_files,
	const std::map<std::string, std::string> &target_files)
{
	std::map<std::string, std::string>::const_iterator it;

	for (it = target_files.begin(); it != target_files.end(); ++it)
	{
		std::vector<unsigned char> blob;
		std::string full;

		if (code_vcs_is_gitlink_oid(it->second)) continue;//submodule: skip, keep the index entry
		full = code_vcs_native_path(this->repo_root, it->first);
		if (this->odb->read_blob_payload(it->second, blob) != 0) return 1;
		if (this->write_worktree_file(full, blob) != 0) return 1;
	}
	for (it = old_files.begin(); it != old_files.end(); ++it)
	{
		std::string full;

		if (target_files.find(it->first) != target_files.end()) continue;
		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		if (code_vcs_is_gitlink_oid(it->second)) continue;//never remove a submodule path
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
//rewrite .code/index from that tree and switch HEAD atomically; local changes are refused.
//P147: a gitlink (submodule) target entry is skipped by checkout_dirty and materialize_files,
//so the checkout succeeds, creates no submodule directory and keeps the placeholder in the
//index; files= counts the flattened tree entries including the skipped gitlink entry.
int Ccode_vcs_tree::cmd_checkout(std::vector<std::string> &args, Ccode_vcs &vcs)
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
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (code_vcs_merge_in_progress(vcs.repo_dir))
	{
		code_vcs_error("merge in progress (use merge --abort)");
		return 1;
	}
	if (this->refs->resolve_checkout_target(target, oid, branch, detached) != 0) return 1;
	if (this->odb->read_object_any(oid, type, payload) != 0) return 1;
	if (type != "commit")
	{
		code_vcs_error("not a commit: " + oid);
		return 1;
	}
	if (this->odb->parse_commit(oid, payload, commit) != 0) return 1;
	if (this->odb->flatten_tree(commit.tree, "", target_files, 0) != 0) return 1;
	if (code_vcs_filter_tree_files(target_files) != 0) return 1;
	if (this->checkout_dirty(target_files, dirty) != 0) return 1;
	if (dirty)
	{
		code_vcs_error("local changes would be overwritten");
		return 1;
	}
	if (this->refs->head_tree_files(old_files) != 0) return 1;
	if (this->materialize_files(old_files, target_files) != 0) return 1;
	if (detached)
	{
		if (this->refs->write_head_atomic(oid + "\n") != 0) return 1;
	}
	else
	{
		if (this->refs->write_head_atomic("ref: refs/heads/" + branch + "\n") != 0) return 1;
	}
	printf("vcs_checkout=ok target=%s mode=%s files=%llu\n", target.c_str(),
		detached ? "detached" : "branch", (unsigned long long)target_files.size());
	return 0;
}

}

#ifndef CODE_VCS_TREE_TEST
#define CODE_VCS_TREE_TEST 0//1
#endif

#if CODE_VCS_TREE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
