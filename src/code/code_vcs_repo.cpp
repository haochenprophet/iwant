#include "code_vcs_repo.h"
#include "code_vcs.h"
#include "code_vcs_remote.h"//code_vcs_init_bare_repo: P118 bare .code skeleton, owned by the remote worker
#include "code_vcs_tree.h"//code_vcs_path_split: repository relative path guard of add
#include "code_vcs_index.h"//code_vcs_index_entry: read-tree/ls-files delegation

#include <stdio.h>

//Ccode_vcs_repo (P135): repository discovery/init/path publication worker of the vcs
//engine, split out of Ccode_vcs. The class holds no repository state of its own: find_repo/
//find_index_repo/cmd_init write the Ccode_vcs repo_root/repo_dir fields, sync_repo copies
//cwd/repo_root/repo_dir into every worker, and read-tree/ls-files/add_path only resolve
//repository and index paths before delegating the bytes to Ccode_vcs_index / Ccode_vcs_tree.

namespace n_code_vcs {

Ccode_vcs_repo::Ccode_vcs_repo()
{
	this->my_init();
}

Ccode_vcs_repo::~Ccode_vcs_repo()
{
}

int Ccode_vcs_repo::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_repo";
	this->alias = "code_vcs_repo";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	return 0;
}

bool Ccode_vcs_repo::find_repo(Ccode_vcs &vcs)
{
	std::string dir = vcs.cwd;
	int depth = 0;

	vcs.repo_root.clear();
	vcs.repo_dir.clear();
	if (dir.empty()) return false;
	while (depth++ < CODE_VCS_MAX_DEPTH)
	{
		std::string parent;

		if (code_vcs_dir_exists(code_vcs_join(dir, ".code")))
		{
			vcs.repo_root = dir;
			vcs.repo_dir = code_vcs_join(dir, ".code");
			this->sync_repo(vcs);
			return true;
		}
		parent = code_vcs_parent(dir);
		if (parent.empty() || parent == dir) break;
		dir = parent;
	}
	return false;
}

//index-aware repository finder (P112): read-tree/ls-files must work in a plain
//git repository, so .git counts as a repository root here; find_repo() keeps the
//.code-only behavior every other subcommand relies on
bool Ccode_vcs_repo::find_index_repo(Ccode_vcs &vcs)
{
	std::string dir = vcs.cwd;
	int depth = 0;

	vcs.repo_root.clear();
	vcs.repo_dir.clear();
	if (dir.empty()) return false;
	while (depth++ < CODE_VCS_MAX_DEPTH)
	{
		std::string parent;

		if (code_vcs_dir_exists(code_vcs_join(dir, ".git")) ||
			code_vcs_dir_exists(code_vcs_join(dir, ".code")))
		{
			vcs.repo_root = dir;
			vcs.repo_dir = code_vcs_join(dir, ".code");
			this->sync_repo(vcs);
			return true;
		}
		parent = code_vcs_parent(dir);
		if (parent.empty() || parent == dir) break;
		dir = parent;
	}
	return false;
}

//publish the repository location to the odb/refs/index/tree/commit/merge/remote/gc/status/
//diff/pack/gitpack workers; moved from Ccode_vcs::sync_repo (P135), which delegates here
void Ccode_vcs_repo::sync_repo(Ccode_vcs &vcs)
{
	this->cwd = vcs.cwd;
	this->repo_root = vcs.repo_root;
	this->repo_dir = vcs.repo_dir;
	vcs.odb.repo_dir = vcs.repo_dir;
	vcs.refs.repo_dir = vcs.repo_dir;
	vcs.index.cwd = vcs.cwd;
	vcs.index.repo_root = vcs.repo_root;
	vcs.index.repo_dir = vcs.repo_dir;
	vcs.tree.cwd = vcs.cwd;
	vcs.tree.repo_root = vcs.repo_root;
	vcs.tree.repo_dir = vcs.repo_dir;
	vcs.commit.cwd = vcs.cwd;
	vcs.commit.repo_root = vcs.repo_root;
	vcs.commit.repo_dir = vcs.repo_dir;
	vcs.merge.cwd = vcs.cwd;
	vcs.merge.repo_root = vcs.repo_root;
	vcs.merge.repo_dir = vcs.repo_dir;
	vcs.remote.cwd = vcs.cwd;
	vcs.remote.repo_root = vcs.repo_root;
	vcs.remote.repo_dir = vcs.repo_dir;
	vcs.gc.cwd = vcs.cwd;
	vcs.gc.repo_root = vcs.repo_root;
	vcs.gc.repo_dir = vcs.repo_dir;
	vcs.status.cwd = vcs.cwd;
	vcs.status.repo_root = vcs.repo_root;
	vcs.status.repo_dir = vcs.repo_dir;
	vcs.diff.cwd = vcs.cwd;
	vcs.diff.repo_root = vcs.repo_root;
	vcs.diff.repo_dir = vcs.repo_dir;
	vcs.pack.cwd = vcs.cwd;
	vcs.pack.repo_root = vcs.repo_root;
	vcs.pack.repo_dir = vcs.repo_dir;
	vcs.gitpack.cwd = vcs.cwd;
	vcs.gitpack.repo_root = vcs.repo_root;
	vcs.gitpack.repo_dir = vcs.repo_dir;
	vcs.transport.cwd = vcs.cwd;
	vcs.transport.repo_root = vcs.repo_root;
	vcs.transport.repo_dir = vcs.repo_dir;
	vcs.gitfmt.cwd = vcs.cwd;
	vcs.gitfmt.repo_root = vcs.repo_root;
	vcs.gitfmt.repo_dir = vcs.repo_dir;
}

int Ccode_vcs_repo::cmd_init(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string root;
	std::string err;
	int bare = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--bare") bare = 1;
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
		else if (root.empty()) root = args[i];
		else
		{
			code_vcs_error("usage: init [--bare] [dir]");
			return 1;
		}
	}
	if (root.empty()) root = vcs.cwd;
	if (!code_vcs_is_abs(root)) root = code_vcs_join(vcs.cwd, root);
	root = code_vcs_normalize(root);
	//the bare skeleton is the same file layout as a work tree repository; --bare only
	//documents that the directory is meant to stay a remote side without a work tree
	if (code_vcs_init_bare_repo(root, err) != 0)
	{
		code_vcs_error(err);
		return 1;
	}
	vcs.repo_root = root;
	vcs.repo_dir = code_vcs_join(root, ".code");
	this->sync_repo(vcs);
	if (bare) printf("vcs_init=ok repo=%s bare=1\n", root.c_str());
	else printf("vcs_init=ok repo=%s\n", root.c_str());
	return 0;
}

//vcs read-tree [--index <path>]: read a git index (DIRC v2/v3, sha1 or sha256
//object names) or the native text L1 .code/index and report the entry count;
//default file is <repo_root>/.git/index, falling back to <repo_root>/.code/index.
//P135: only the option/path resolution lives here, the index bytes are Ccode_vcs_index's.
int Ccode_vcs_repo::cmd_read_tree(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string index_path;
	int explicit_path = 0;
	size_t i;
	std::vector<code_vcs_index_entry> entries;
	std::string source;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--index")
		{
			if (i + 1 >= args.size() || args[i + 1].empty())
			{
				code_vcs_error("usage: read-tree [--index <path>]");
				return 1;
			}
			index_path = args[++i];
			explicit_path = 1;
		}
		else if (a.size() > 8 && a.compare(0, 8, "--index=") == 0)
		{
			index_path = a.substr(8);
			explicit_path = 1;
			if (index_path.empty())
			{
				code_vcs_error("usage: read-tree [--index <path>]");
				return 1;
			}
		}
		else
		{
			code_vcs_error("unknown option: " + a);
			code_vcs_error("usage: read-tree [--index <path>]");
			return 1;
		}
	}
	if (!explicit_path)
	{
		if (!this->find_index_repo(vcs))
		{
			code_vcs_error("not a repository (no .git or .code directory from " + vcs.cwd + ")");
			return 1;
		}
		index_path = vcs.index.default_index_path();
		if (index_path.empty())
		{
			code_vcs_error("invalid index: no index file (.git/index or .code/index)");
			return 1;
		}
	}
	else
	{
		if (!code_vcs_is_abs(index_path)) index_path = code_vcs_join(vcs.cwd, index_path);
		index_path = code_vcs_normalize(index_path);
	}
	if (vcs.index.read_index(index_path, entries, source) != 0) return 1;
	printf("vcs_read_tree=ok entries=%u source=%s\n",
		(unsigned int)entries.size(), source.c_str());
	return 0;
}

//vcs ls-files [--stage]: list the entries of the default index
//(.git/index first, then .code/index); --stage adds the merge stage column.
//P135: the default index path resolution lives here, the index bytes are Ccode_vcs_index's.
int Ccode_vcs_repo::cmd_ls_files(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	int with_stage = 0;
	size_t i;
	std::vector<code_vcs_index_entry> entries;
	std::string source;
	std::string index_path;
	size_t k;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--stage") with_stage = 1;
		else
		{
			code_vcs_error("unknown option: " + args[i]);
			code_vcs_error("usage: ls-files [--stage]");
			return 1;
		}
	}
	if (!this->find_index_repo(vcs))
	{
		code_vcs_error("not a repository (no .git or .code directory from " + vcs.cwd + ")");
		return 1;
	}
	index_path = vcs.index.default_index_path();
	if (index_path.empty())
	{
		code_vcs_error("invalid index: no index file (.git/index or .code/index)");
		return 1;
	}
	if (vcs.index.read_index(index_path, entries, source) != 0) return 1;
	for (k = 0; k < entries.size(); ++k)
	{
		if (with_stage)
		{
			printf("vcs_ls_files_line %o %s %u %s\n", entries[k].mode,
				entries[k].oid.c_str(), entries[k].stage, entries[k].path.c_str());
		}
		else
		{
			printf("vcs_ls_files_line %o %s %s\n", entries[k].mode,
				entries[k].oid.c_str(), entries[k].path.c_str());
		}
	}
	printf("vcs_ls_files=ok files=%u\n", (unsigned int)entries.size());
	return 0;
}

//the repository rooted half of "add": normalize the argument against cwd, guard the
//work tree (missing path, symlink, outside repository, .code internals) and compute the
//'/'-separated repo relative path; the staging walk/hash/status bookkeeping is delegated
//to Ccode_vcs_tree. Moved verbatim from Ccode_vcs::add_path (P135).
int Ccode_vcs_repo::add_path(const std::string &arg, std::map<std::string, std::string> &changes,
	Ccode_vcs &vcs)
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
	else full = code_vcs_normalize(code_vcs_join(vcs.cwd, arg));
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
	if (vcs.tree.rel_from_root(full, rel) != 0)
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
		std::string check = vcs.repo_root;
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
	if (is_dir) return vcs.tree.walk_add(full, rel, 0, changes);
	ret = vcs.tree.add_file(full, rel, changes);
	if (ret == 2)
	{
		//explicit "add <file>": the user named this exact path, so an oversized
		//file stays an error (the recursive walk is the one that skips).
		code_vcs_error("file too large (max 64 MiB): " + rel);
		return 1;
	}
	return ret;
}

}

#ifndef CODE_VCS_REPO_TEST
#define CODE_VCS_REPO_TEST 0//1
#endif

#if CODE_VCS_REPO_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
