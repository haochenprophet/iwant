#include "code_vcs_branch.h"
#include "code_vcs.h"

#include <stdio.h>
#include <string.h>

//Ccode_vcs_branch (P139): branch/tag/packed-refs command layer of the vcs engine, split
//out of Ccode_vcs. The three command bodies and their two delete helpers moved verbatim
//(member accesses rewritten to the Ccode_vcs argument), so every output line, stderr line
//and exit code stays byte identical; the ref store stays Ccode_vcs_refs (lock+rename,
//delete_ref, pack_refs), the ancestor walk stays Ccode_vcs_commit and the annotated tag
//object write stays Ccode_vcs_odb, so no ref/commit/object algorithm is duplicated here.

namespace n_code_vcs {

Ccode_vcs_branch::Ccode_vcs_branch()
{
	this->my_init();
}

Ccode_vcs_branch::~Ccode_vcs_branch()
{
}

int Ccode_vcs_branch::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_branch";
	this->alias = "code_vcs_branch";
	return 0;
}

//P131: "branch -d|-D <name>" - delete refs/heads/<name>. The checked out branch is always
//refused; -d additionally refuses a tip that is not an ancestor of HEAD (git "not fully
//merged"), -D skips that check and still refuses the checked out branch. The merge test
//uses the same collect_ancestors walk as merge/rev-list, so a tip equal to HEAD or reachable
//from it counts as merged; a detached HEAD has no checked out branch, so any branch may be
//deleted. The ref store change is Ccode_vcs_refs::delete_ref (loose + packed-refs).
static int code_vcs_branch_delete(Ccode_vcs &vcs, const std::string &name, bool force)
{
	std::string ref_name = "refs/heads/" + name;
	std::string head_ref;
	std::string head_sha;
	std::string oid;
	bool found = false;
	bool deleted = false;

	if (!code_vcs_is_valid_short_ref_name("refs/heads/", name))
	{
		code_vcs_error("invalid branch name: " + name);
		return 1;
	}
	if (vcs.refs.read_head(head_ref, head_sha) < 0) return 1;
	if (vcs.refs.read_ref_value(ref_name, oid, found) != 0) return 1;
	if (!found)
	{
		code_vcs_error("branch not found: " + name);
		return 1;
	}
	if (!head_ref.empty() && head_ref == ref_name)
	{
		code_vcs_error("can not delete the checked out branch");
		return 1;
	}
	if (!force)
	{
		bool merged = false;

		if (!head_sha.empty())
		{
			std::map<std::string, char> ancestors;

			if (vcs.commit.collect_ancestors(head_sha, ancestors) != 0) return 1;
			merged = ancestors.find(oid) != ancestors.end();
		}
		if (!merged)
		{
			code_vcs_error("branch not fully merged: " + name);
			code_vcs_warn("use -D to force delete: " + name);
			return 1;
		}
	}
	if (vcs.refs.delete_ref(ref_name, deleted) != 0) return 1;
	if (!deleted)
	{
		code_vcs_error("branch not found: " + name);
		return 1;
	}
	printf("vcs_branch_delete=ok name=%s\n", name.c_str());
	return 0;
}

//P131: "tag -d <name>" - delete refs/tags/<name>, lightweight or annotated. The ref store
//change goes through Ccode_vcs_refs::delete_ref (loose + packed-refs entry and its
//"^<peeled>" line). The tag object stays in the object store, exactly like git only removes
//the ref; a missing tag is a "tag not found" error, not a silent success.
static int code_vcs_tag_delete(Ccode_vcs &vcs, const std::string &name)
{
	std::string ref_name = "refs/tags/" + name;
	bool found = false;

	if (!code_vcs_is_valid_short_ref_name("refs/tags/", name))
	{
		code_vcs_error("invalid tag name: " + name);
		return 1;
	}
	if (vcs.refs.delete_ref(ref_name, found) != 0) return 1;
	if (!found)
	{
		code_vcs_error("tag not found: " + name);
		return 1;
	}
	printf("vcs_tag_delete=ok name=%s\n", name.c_str());
	return 0;
}

//vcs branch [<name> [<rev>]]: no name lists refs/heads (current branch gets a " *" suffix);
//a name creates refs/heads/<name> at <rev> (default HEAD) through ref lock file + rename.
//P131: "branch -d|-D <name>" deletes one branch instead (see code_vcs_branch_delete).
int Ccode_vcs_branch::cmd_branch(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string name;
	std::string rev;
	std::string ref_name;
	std::string oid;
	std::string head_ref;
	std::string head_sha;
	bool delete_mode = false;
	bool force = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-d" || a == "-D")
		{
			if (delete_mode)
			{
				code_vcs_error("usage: branch -d|-D <name>");
				return 1;
			}
			delete_mode = true;
			force = (a == "-D");
			continue;
		}
		if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		if (name.empty()) name = a;
		else if (!delete_mode && rev.empty()) rev = a;
		else
		{
			if (delete_mode) code_vcs_error("usage: branch -d|-D <name>");
			else code_vcs_error("usage: branch [<name> [<rev>]]");
			return 1;
		}
	}
	if (delete_mode && (name.empty() || !rev.empty()))
	{
		code_vcs_error("usage: branch -d|-D <name>");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (delete_mode) return code_vcs_branch_delete(vcs, name, force);
	if (name.empty())
	{
		std::map<std::string, std::string> refs;
		std::map<std::string, std::string>::const_iterator it;
		unsigned int branches = 0;

		if (vcs.refs.read_head(head_ref, head_sha) < 0) return 1;
		if (vcs.refs.list_refs("refs/heads", refs) != 0) return 1;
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
	if (vcs.refs.resolve_commit(rev, oid) != 0) return 1;
	ref_name = "refs/heads/" + name;
	if (vcs.refs.ref_exists(ref_name))
	{
		code_vcs_error("branch already exists: " + name);
		return 1;
	}
	if (vcs.refs.create_ref_locked(ref_name, oid) != 0) return 1;
	printf("vcs_branch=ok name=%s sha=%s\n", name.c_str(), oid.c_str());
	return 0;
}

//vcs tag [<name> [<rev>]] [-m <msg>]: no name lists refs/tags (annotated tags are peeled);
//-m writes a git-format "tag" object, otherwise the ref points at the commit directly.
//P131: "tag -d <name>" deletes one tag instead (see code_vcs_tag_delete).
int Ccode_vcs_branch::cmd_tag(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	std::string name;
	std::string rev;
	std::string message;
	std::string ref_name;
	std::string oid;
	bool have_message = false;
	bool delete_mode = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-d")
		{
			if (delete_mode || have_message)
			{
				code_vcs_error("usage: tag -d <name>");
				return 1;
			}
			delete_mode = true;
		}
		else if (a == "-m" || a == "--message")
		{
			if (delete_mode)
			{
				code_vcs_error("usage: tag -d <name>");
				return 1;
			}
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
		else if (!delete_mode && rev.empty()) rev = a;
		else
		{
			if (delete_mode) code_vcs_error("usage: tag -d <name>");
			else code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
			return 1;
		}
	}
	if (delete_mode && (name.empty() || !rev.empty() || have_message))
	{
		code_vcs_error("usage: tag -d <name>");
		return 1;
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (delete_mode) return code_vcs_tag_delete(vcs, name);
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
		if (vcs.refs.list_refs("refs/tags", refs) != 0) return 1;
		for (it = refs.begin(); it != refs.end(); ++it)
		{
			std::string short_name = it->first.substr(strlen("refs/tags/"));
			std::string peeled;

			if (vcs.refs.peel_tag(it->second, peeled) != 0)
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
	if (vcs.refs.resolve_commit(rev, oid) != 0) return 1;
	ref_name = "refs/tags/" + name;
	if (vcs.refs.ref_exists(ref_name))
	{
		code_vcs_error("tag already exists: " + name);
		return 1;
	}
	if (!have_message)
	{
		if (vcs.refs.create_ref_locked(ref_name, oid) != 0) return 1;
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
		if (vcs.commit.read_ident("", "", ident) != 0) return 1;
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
		if (vcs.odb.write_object("tag", payload, tag_oid) != 0) return 1;
		if (vcs.refs.create_ref_locked(ref_name, tag_oid) != 0) return 1;
		printf("vcs_tag=ok name=%s sha=%s object=%s\n", name.c_str(), tag_oid.c_str(), oid.c_str());
	}
	return 0;
}

//P129: "pack-refs [--prune]" is implemented by Ccode_vcs_refs::pack_refs (git style
//.code/packed-refs writer + reader merge, temporary file + atomic rename, prune of the
//packed loose ref files and empty directories); the command object only parses the option
int Ccode_vcs_branch::cmd_pack_refs(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	bool prune = false;
	int packed_count = 0;
	int pruned_count = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--prune") prune = true;
		else if (!args[i].empty() && args[i][0] == '-')
		{
			code_vcs_error("unknown option: " + args[i]);
			return 1;
		}
		else
		{
			code_vcs_error("usage: pack-refs [--prune]");
			return 1;
		}
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (vcs.refs.pack_refs(prune, packed_count, pruned_count) != 0) return 1;
	printf("vcs_pack_refs=ok refs=%d pruned=%d\n", packed_count, pruned_count);
	return 0;
}

}

#ifndef CODE_VCS_BRANCH_TEST
#define CODE_VCS_BRANCH_TEST 0//1
#endif

#if CODE_VCS_BRANCH_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
