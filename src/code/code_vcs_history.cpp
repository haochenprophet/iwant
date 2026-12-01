#include "code_vcs_history.h"
#include "code_vcs.h"

#include <stdio.h>

//Ccode_vcs_history (P140): reflog/reset command layer of the vcs engine, split out of
//Ccode_vcs. The two command bodies and their file-local reflog entry key helper moved
//verbatim (member accesses rewritten to the Ccode_vcs argument and the repository
//finders to vcs.find_repo()), so every output line, stderr line and exit code stays byte
//identical; the command layer keeps two one line delegates. The reflog read side stays
//Ccode_vcs_refs::read_head/read_reflog, the reset index/work tree materialization stays
//Ccode_vcs_tree::save_index/materialize_files and the ref move stays
//Ccode_vcs_refs::update_ref_atomic, so no ref/index/tree algorithm is duplicated here.

namespace n_code_vcs {

Ccode_vcs_history::Ccode_vcs_history()
{
	this->my_init();
}

Ccode_vcs_history::~Ccode_vcs_history()
{
}

int Ccode_vcs_history::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_history";
	this->alias = "code_vcs_history";
	return 0;
}

//P119: key of one reflog entry, used to merge the HEAD and branch reflogs without
//printing the same line twice (update_ref_atomic appends the line to both files)
static std::string code_vcs_reflog_entry_key(const code_vcs_reflog_entry &entry)
{
	return entry.old_sha + " " + entry.new_sha + " " + entry.ident + "\t" + entry.message;
}

//P119: "reflog [show] [--limit N]" prints "<old> <new> <ident> <msg>" reflog lines.
//The HEAD reflog is the primary source; when it is missing the current branch reflog is
//used instead and a branch reflog only supplies lines the HEAD reflog does not hold.
//Lines are printed oldest first and --limit keeps the newest N lines; a missing reflog
//is "no reflog entries" (exit 1), a malformed line is skipped by read_reflog.
int Ccode_vcs_history::cmd_reflog(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	int show = 0;
	int have_limit = 0;
	long long limit = -1;
	size_t i;
	std::string head_ref;
	std::string head_sha;
	std::vector<code_vcs_reflog_entry> entries;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "show")
		{
			if (show)
			{
				code_vcs_error("usage: reflog [show] [--limit N]");
				return 1;
			}
			show = 1;
		}
		else if (a == "--limit")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error("usage: reflog [show] [--limit N]");
				return 1;
			}
			if (!code_vcs_parse_count(args[i + 1], limit))
			{
				code_vcs_error("invalid --limit: " + args[i + 1]);
				return 1;
			}
			++i;
			have_limit = 1;
		}
		else if (a.size() >= 8 && a.compare(0, 8, "--limit=") == 0)
		{
			std::string value = a.substr(8);

			if (!code_vcs_parse_count(value, limit))
			{
				code_vcs_error("invalid --limit: " + value);
				return 1;
			}
			have_limit = 1;
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			code_vcs_error("usage: reflog [show] [--limit N]");
			return 1;
		}
		else
		{
			code_vcs_error("usage: reflog [show] [--limit N]");
			return 1;
		}
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (vcs.refs.read_head(head_ref, head_sha) < 0) return 1;
	if (vcs.refs.read_reflog(code_vcs_join(vcs.repo_dir, "logs/HEAD"), entries) != 0) return 1;
	if (!head_ref.empty())
	{
		std::vector<code_vcs_reflog_entry> branch_entries;

		if (vcs.refs.read_reflog(code_vcs_join(code_vcs_join(vcs.repo_dir, "logs"), head_ref),
			branch_entries) != 0)
		{
			return 1;
		}
		if (entries.empty())
		{
			entries = branch_entries;
		}
		else
		{
			std::map<std::string, char> seen;
			size_t k;

			for (k = 0; k < entries.size(); ++k)
			{
				seen[code_vcs_reflog_entry_key(entries[k])] = 1;
			}
			for (k = 0; k < branch_entries.size(); ++k)
			{
				std::string key = code_vcs_reflog_entry_key(branch_entries[k]);

				if (seen.find(key) != seen.end()) continue;
				seen[key] = 1;
				entries.push_back(branch_entries[k]);
			}
		}
	}
	if (entries.empty())
	{
		code_vcs_error("no reflog entries");
		return 1;
	}
	{
		size_t start = 0;

		if (have_limit && (unsigned long long)limit < entries.size())
		{
			start = entries.size() - (size_t)limit;
		}
		for (i = start; i < entries.size(); ++i)
		{
			const code_vcs_reflog_entry &entry = entries[i];

			if (entry.message.empty())
			{
				printf("vcs_reflog_line %s %s %s\n", entry.old_sha.c_str(),
					entry.new_sha.c_str(), entry.ident.c_str());
			}
			else
			{
				printf("vcs_reflog_line %s %s %s %s\n", entry.old_sha.c_str(),
					entry.new_sha.c_str(), entry.ident.c_str(), entry.message.c_str());
			}
		}
		printf("vcs_reflog=ok entries=%llu\n", (unsigned long long)(entries.size() - start));
	}
	return 0;
}

//P119: "reset [--soft|--mixed|--hard] [<rev>]" moves the current branch ref (or a detached
//HEAD) to <rev> (default HEAD). --soft keeps index/work tree, --mixed rewrites the index
//from the target tree (stage 0, L1 text index) and --hard also materializes the target tree
//into the work tree, overwriting uncommitted changes and deleting the tracked files that
//left the tree (untracked files stay, like git reset --hard). The ref moves last through
//the atomic update, so the reflog line "reset: moving to <rev>" is appended only after the
//index/work tree are done. Refused while MERGE_HEAD/CHERRY_PICK_HEAD/REBASE_HEAD exists.
int Ccode_vcs_history::cmd_reset(std::vector<std::string> &args, Ccode_vcs &vcs)
{
	int mode = 1;//0 soft / 1 mixed / 2 hard
	int have_mode = 0;
	const char *mode_name;
	std::string rev;
	size_t i;
	std::string head_ref;
	std::string head_sha;
	std::string target_oid;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit target_commit;
	std::map<std::string, std::string> target_files;
	std::map<std::string, std::string> old_files;
	code_vcs_ident ident;
	std::string ident_text;
	std::string ref_name;
	std::string message;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--soft" || a == "--mixed" || a == "--hard")
		{
			if (have_mode)
			{
				code_vcs_error("usage: reset [--soft|--mixed|--hard] [<rev>]");
				return 1;
			}
			mode = a == "--soft" ? 0 : (a == "--mixed" ? 1 : 2);
			have_mode = 1;
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			code_vcs_error("usage: reset [--soft|--mixed|--hard] [<rev>]");
			return 1;
		}
		else if (rev.empty())
		{
			rev = a;
		}
		else
		{
			code_vcs_error("usage: reset [--soft|--mixed|--hard] [<rev>]");
			return 1;
		}
	}
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (code_vcs_merge_in_progress(vcs.repo_dir) ||
		code_vcs_cherry_pick_in_progress(vcs.repo_dir) ||
		code_vcs_rebase_in_progress(vcs.repo_dir))
	{
		code_vcs_error("merge state in progress");
		return 1;
	}
	if (vcs.refs.read_head(head_ref, head_sha) < 0) return 1;
	if (vcs.refs.resolve_commit(rev, target_oid) != 0) return 1;
	if (vcs.odb.read_object_any(target_oid, type, payload) != 0) return 1;
	if (vcs.commit.parse_commit(target_oid, payload, target_commit) != 0) return 1;
	if (vcs.odb.flatten_tree(target_commit.tree, "", target_files, 0) != 0) return 1;
	if (code_vcs_filter_tree_files(target_files) != 0) return 1;
	if (mode == 2)
	{
		if (vcs.refs.head_tree_files(old_files) != 0) return 1;
		if (vcs.tree.materialize_files(old_files, target_files) != 0) return 1;
	}
	else if (mode == 1)
	{
		if (vcs.tree.save_index(target_files) != 0) return 1;
	}
	if (vcs.commit.read_ident("", "", ident) != 0) return 1;
	ident_text = code_vcs_ident_text(ident);
	ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;
	mode_name = mode == 0 ? "soft" : (mode == 1 ? "mixed" : "hard");
	message = "reset: moving to " + (rev.empty() ? std::string("HEAD") : rev);
	if (vcs.refs.update_ref_atomic(ref_name, target_oid, head_sha, ident_text, message) != 0)
	{
		return 1;
	}
	printf("vcs_reset=ok mode=%s target=%s from=%s\n", mode_name, target_oid.c_str(),
		head_sha.empty() ? "-" : head_sha.c_str());
	return 0;
}

}

#ifndef CODE_VCS_HISTORY_TEST
#define CODE_VCS_HISTORY_TEST 0//1
#endif

#if CODE_VCS_HISTORY_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
