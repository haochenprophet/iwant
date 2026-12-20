#include "code_vcs_gitfmt.h"
#include "code_vcs.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if WINDOWS_OS
#include <io.h>
#define CODE_VCS_GITFMT_DUP(fd) _dup(fd)
#define CODE_VCS_GITFMT_DUP2(src, dst) _dup2(src, dst)
#define CODE_VCS_GITFMT_CLOSE(fd) _close(fd)
#define CODE_VCS_GITFMT_FILENO(fp) _fileno(fp)
#else
#include <unistd.h>
#define CODE_VCS_GITFMT_DUP(fd) dup(fd)
#define CODE_VCS_GITFMT_DUP2(src, dst) dup2(src, dst)
#define CODE_VCS_GITFMT_CLOSE(fd) close(fd)
#define CODE_VCS_GITFMT_FILENO(fp) fileno(fp)
#endif

//Ccode_vcs_gitfmt (P172): capture the machine output of a command and print the same result in
//the shape of the corresponding git command. The capture is fd level (dup2 the temp file over
//fd 1), so the command workers keep using printf and the machine validators see no change.
//Round P172 covers init/add/commit/status/diff; the later batches add the remaining commands.

namespace n_code_vcs {
	//git prints "@@ -1 +1 @@" instead of "@@ -1,1 +1,1 @@" when a side has one line
	static std::string gitfmt_compact_hunk(const std::string &line)
	{
		size_t start = line.find("@@");
		size_t end;
		std::string spec;
		std::string out = "@@";
		size_t i = 0;

		if (start != 0) return line;
		end = line.find("@@", 2);
		if (end == std::string::npos) return line;
		spec = line.substr(2, end - 2);
		while (i < spec.size())
		{
			if (i + 2 <= spec.size() && spec.compare(i, 2, ",1") == 0 &&
				(i + 2 == spec.size() || spec[i + 2] == ' '))
			{
				i += 2;
				continue;
			}
			out.push_back(spec[i]);
			++i;
		}
		out += line.substr(end);
		return out;
	}


	static bool gitfmt_bool_arg(const std::vector<std::string> &args, const char *name)
	{
		size_t i;

		for (i = 0; i < args.size(); ++i)
		{
			if (args[i] == name) return true;
		}
		return false;
	}

	static void gitfmt_split_lines(const std::string &text, std::vector<std::string> &lines)
	{
		size_t begin = 0;

		lines.clear();
		while (begin <= text.size())
		{
			size_t end = text.find('\n', begin);
			std::string line = text.substr(begin, end == std::string::npos ? std::string::npos : end - begin);

			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			if (!line.empty()) lines.push_back(line);
			if (end == std::string::npos) break;
			begin = end + 1;
		}
	}

	//"vcs_xxx=ok key=value key2=value" -> value of key (empty when absent)
	static std::string gitfmt_field(const std::string &line, const char *key)
	{
		std::string needle = std::string(" ") + key + "=";
		size_t pos = line.find(needle);

		if (pos != std::string::npos)
		{
			pos += needle.size();
		}
		else
		{
			needle = std::string(key) + "=";
			pos = line.find(needle);
			if (pos != 0) return std::string();
			pos += needle.size();
		}
		{
			size_t end = line.find(' ', pos);

			return line.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
		}
	}

	static std::string gitfmt_line_with(const std::string &text, const char *prefix,
		const char *key)
	{
		std::vector<std::string> lines;
		size_t i;

		gitfmt_split_lines(text, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, strlen(prefix), prefix) == 0) return gitfmt_field(lines[i], key);
		}
		return std::string();
	}

	Ccode_vcs_gitfmt::Ccode_vcs_gitfmt()
	{
		this->my_init();
	}

	Ccode_vcs_gitfmt::~Ccode_vcs_gitfmt()
	{
	}

	int Ccode_vcs_gitfmt::my_init(void *p)
	{
		(void)p;
		this->name = "Ccode_vcs_gitfmt";
		this->alias = "code_vcs_gitfmt";
		this->enabled = false;
		this->abbrev = 7;
		this->cwd.clear();
		this->repo_root.clear();
		this->repo_dir.clear();
		this->odb = nullptr;
		this->refs = nullptr;
		return 0;
	}

	std::string Ccode_vcs_gitfmt::abbrev_oid(const std::string &oid) const
	{
		if (oid.size() <= this->abbrev) return oid;
		return oid.substr(0, this->abbrev);
	}

	int Ccode_vcs_gitfmt::capture_begin(std::string &path, int &saved_fd)
	{
		FILE *fp = nullptr;

		const char *tmp_dir = getenv("TEMP");
		saved_fd = -1;
		if (!tmp_dir || !*tmp_dir) tmp_dir = getenv("TMP");
		if (!tmp_dir || !*tmp_dir) tmp_dir = this->cwd.c_str();
		if (code_vcs_open_temp(tmp_dir, "gitfmt", path, &fp) != 0) return 1;
		fflush(stdout);
		saved_fd = CODE_VCS_GITFMT_DUP(CODE_VCS_GITFMT_FILENO(stdout));
		if (saved_fd < 0 || CODE_VCS_GITFMT_DUP2(CODE_VCS_GITFMT_FILENO(fp), CODE_VCS_GITFMT_FILENO(stdout)) < 0)
		{
			fclose(fp);
			std::remove(path.c_str());
			return 1;
		}
		fclose(fp);
		return 0;
	}

	int Ccode_vcs_gitfmt::capture_end(int saved_fd, const std::string &path, std::string &out)
	{
		std::string data;
		std::vector<char> buf(4096);
		size_t got;
		FILE *fp;

		fflush(stdout);
		CODE_VCS_GITFMT_DUP2(saved_fd, CODE_VCS_GITFMT_FILENO(stdout));
		CODE_VCS_GITFMT_CLOSE(saved_fd);
		out.clear();
		fp = fopen(path.c_str(), "rb");
		if (!fp)
		{
			std::remove(path.c_str());
			return 1;
		}
		while ((got = fread(&buf[0], 1, buf.size(), fp)) > 0) out.append(&buf[0], got);
		fclose(fp);
		std::remove(path.c_str());
		return 0;
	}

	void Ccode_vcs_gitfmt::capture_discard(int saved_fd, const std::string &path)
	{
		fflush(stdout);
		CODE_VCS_GITFMT_DUP2(saved_fd, CODE_VCS_GITFMT_FILENO(stdout));
		CODE_VCS_GITFMT_CLOSE(saved_fd);
		std::remove(path.c_str());
	}

	//"ref: refs/heads/<branch>\n" -> branch; unborn = the ref file does not exist yet
	bool Ccode_vcs_gitfmt::read_head_branch(std::string &branch, bool &unborn) const
	{
		std::string head;
		std::string path;

		branch.clear();
		unborn = true;
		if (!this->odb || this->repo_dir.empty()) return false;
		path = code_vcs_join(this->repo_dir, "HEAD");
		if (this->odb->read_text(path, head, 4096) != 0) return false;
		code_vcs_trim(head);
		if (head.compare(0, 5, "ref: ") != 0) return false;
		branch = head.substr(5);
		code_vcs_trim(branch);
		if (branch.compare(0, 11, "refs/heads/") != 0) return false;
		branch = branch.substr(11);
		unborn = !this->refs->ref_exists("refs/heads/" + branch);
		return true;
	}

	int Ccode_vcs_gitfmt::git_init(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		std::string repo;
		int saved_fd;
		bool bare = gitfmt_bool_arg(args, "--bare");
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.repo.cmd_init(args, vcs);
		rc = vcs.repo.cmd_init(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		repo = gitfmt_line_with(out, "vcs_init=ok", "repo");
		if (repo.empty()) repo = vcs.repo_root;
		printf("Initialized empty iwant code repository in %s/.code/%s\n", repo.c_str(),
			bare ? "" : "");
		return 0;
	}

	int Ccode_vcs_gitfmt::git_add(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.work.cmd_add(args, vcs);
		rc = vcs.work.cmd_add(args, vcs);
		capture_discard(saved_fd, path);
		return rc;
	}

	int Ccode_vcs_gitfmt::git_diff(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		size_t i;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.diff.cmd_diff(args, vcs);
		rc = vcs.diff.cmd_diff(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, 3, "---") == 0 && lines[i].compare(0, 6, "--- a/") == 0)
			{
				std::string file = lines[i].substr(6);

				printf("diff --git a/%s b/%s\n", file.c_str(), file.c_str());
			}
			if (lines[i].compare(0, 8, "vcs_diff") == 0) continue;
			if (lines[i].compare(0, 2, "@@") == 0)
			{
				printf("%s\n", gitfmt_compact_hunk(lines[i]).c_str());
				continue;
			}
			printf("%s\n", lines[i].c_str());
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_commit(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::map<std::string, std::string> heads;
		std::vector<std::string> lines;
		std::vector<std::string> index_lines;
		std::vector<std::string> new_files;
		std::string staged_path;
		std::string staged_out;
		std::string path;
		std::string out;
		std::string sha;
		std::string parent;
		std::string branch;
		std::string subject;
		std::string stat_line;
		std::string files_changed;
		std::string added;
		std::string removed;
		unsigned int abbrev_len;
		size_t i;
		int saved_fd;
		int rc;
		bool unborn = false;
		bool root_commit;

		subject.clear();
		for (i = 0; i + 1 < args.size(); ++i)
		{
			if (args[i] == "-m")
			{
				subject = args[i + 1];
				break;
			}
		}
		//staged diff gives the files/insertions/deletions numbers before the commit moves HEAD
		if (this->capture_begin(staged_path, saved_fd) != 0) return vcs.work.cmd_commit(args, vcs);
		{
			std::vector<std::string> diff_args;

			diff_args.push_back("diff");
			diff_args.push_back("--cached");
			rc = vcs.diff.cmd_diff(diff_args, vcs);
			(void)rc;
		}
		capture_end(saved_fd, staged_path, staged_out);
		files_changed = gitfmt_line_with(staged_out, "vcs_diff=ok", "files");
		added = gitfmt_line_with(staged_out, "vcs_diff=ok", "added");
		removed = gitfmt_line_with(staged_out, "vcs_diff=ok", "removed");
		//new file list: index entries whose path is not in the HEAD tree
		if (this->refs->head_tree_files(heads) != 0) heads.clear();
		if (this->capture_begin(path, saved_fd) != 0) return vcs.work.cmd_commit(args, vcs);
		{
			std::vector<std::string> ls_args;

			ls_args.push_back("ls-files");
			ls_args.push_back("--stage");
			rc = vcs.repo.cmd_ls_files(ls_args, vcs);
			(void)rc;
		}
		capture_end(saved_fd, path, out);
		gitfmt_split_lines(out, index_lines);
		for (i = 0; i < index_lines.size(); ++i)
		{
			std::string line = index_lines[i];

			if (line.compare(0, 17, "vcs_ls_files_line") != 0) continue;
			{
				std::vector<std::string> parts;
				size_t begin = 0;

				while (begin <= line.size())
				{
					size_t end = line.find(' ', begin);

					parts.push_back(line.substr(begin, end == std::string::npos ? std::string::npos : end - begin));
					if (end == std::string::npos) break;
					begin = end + 1;
				}
				if (parts.size() >= 5 && heads.find(parts[4]) == heads.end()) new_files.push_back(parts[4]);
			}
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.work.cmd_commit(args, vcs);
		rc = vcs.work.cmd_commit(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		sha = gitfmt_line_with(out, "vcs_commit=ok", "sha");
		parent = gitfmt_line_with(out, "vcs_commit=ok", "parent");
		root_commit = parent.empty() || parent == "none";
		read_head_branch(branch, unborn);
		(void)unborn;
		(void)unborn;
		if (branch.empty()) branch = "master";
		abbrev_len = this->abbrev;
		printf("[%s%s %s] %s\n", branch.c_str(), root_commit ? " (root-commit)" : "",
			sha.size() > abbrev_len ? sha.substr(0, abbrev_len).c_str() : sha.c_str(),
			subject.empty() ? "(no message)" : subject.c_str());
		stat_line = files_changed;
		if (!stat_line.empty() && stat_line != "0")
		{
			unsigned long long f = strtoull(stat_line.c_str(), nullptr, 10);
			unsigned long long a = strtoull(added.empty() ? "0" : added.c_str(), nullptr, 10);
			unsigned long long r = strtoull(removed.empty() ? "0" : removed.c_str(), nullptr, 10);

			printf(" %llu file%s changed", f, f == 1 ? "" : "s");
			if (a > 0)
			{
				printf(", %llu insertion%s(+)", a, a == 1 ? "" : "s");
			}
			if (r > 0)
			{
				printf(", %llu deletion%s(-)", r, r == 1 ? "" : "s");
			}
			printf("\n");
		}
		for (i = 0; i < new_files.size(); ++i)
		{
			printf(" create mode 100644 %s\n", new_files[i].c_str());
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_status(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::map<std::string, std::string> heads;
		std::map<std::string, std::string> index_map;
		std::vector<std::string> lines;
		std::vector<std::string> ls_lines;
		std::vector<std::string> staged_new;
		std::vector<std::string> staged_modified;
		std::vector<std::string> staged_deleted;
		std::vector<std::string> unstaged;
		std::vector<std::string> untracked;
		std::string path;
		std::string out;
		std::string branch;
		std::string status_path;
		std::string status_out;
		bool porcelain = gitfmt_bool_arg(args, "--porcelain");
		bool unborn = false;
		size_t i;
		int saved_fd;
		int rc;

		if (this->capture_begin(status_path, saved_fd) != 0) return vcs.status.cmd_status(args, vcs);
		rc = vcs.status.cmd_status(args, vcs);
		capture_end(saved_fd, status_path, status_out);
		if (rc != 0) return rc;
		if (this->capture_begin(path, saved_fd) != 0) return vcs.repo.cmd_ls_files(args, vcs);
		{
			std::vector<std::string> ls_args;

			ls_args.push_back("ls-files");
			ls_args.push_back("--stage");
			rc = vcs.repo.cmd_ls_files(ls_args, vcs);
			(void)rc;
		}
		capture_end(saved_fd, path, out);
		gitfmt_split_lines(out, ls_lines);
		if (this->refs->head_tree_files(heads) != 0) heads.clear();
		for (i = 0; i < ls_lines.size(); ++i)
		{
			const std::string &line = ls_lines[i];
			std::vector<std::string> parts;
			size_t begin = 0;

			if (line.compare(0, 17, "vcs_ls_files_line") != 0) continue;
			while (begin <= line.size())
			{
				size_t end = line.find(' ', begin);

				parts.push_back(line.substr(begin, end == std::string::npos ? std::string::npos : end - begin));
				if (end == std::string::npos) break;
				begin = end + 1;
			}
			if (parts.size() < 5) continue;
			index_map[parts[4]] = parts[2];
		}
		{
			std::map<std::string, std::string>::const_iterator it;

			for (it = index_map.begin(); it != index_map.end(); ++it)
			{
				std::map<std::string, std::string>::const_iterator head = heads.find(it->first);

				if (head == heads.end()) staged_new.push_back(it->first);
				else if (head->second != it->second) staged_modified.push_back(it->first);
			}
			for (it = heads.begin(); it != heads.end(); ++it)
			{
				if (index_map.find(it->first) == index_map.end()) staged_deleted.push_back(it->first);
			}
		}
		gitfmt_split_lines(status_out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			std::string line = lines[i];
			size_t space1;

			if (line.compare(0, 15, "vcs_status_line") != 0) continue;
			space1 = line.find(' ', 16);
			if (space1 == std::string::npos) continue;
			{
				std::string code = line.substr(16, space1 - 16);
				std::string name = line.substr(space1 + 1);

				if (code == "??") untracked.push_back(name);
				else unstaged.push_back(name);
			}
		}
		read_head_branch(branch, unborn);
		(void)unborn;
		(void)unborn;
		if (branch.empty()) branch = "master";
		if (porcelain)
		{
			for (i = 0; i < staged_new.size(); ++i) printf("A  %s\n", staged_new[i].c_str());
			for (i = 0; i < staged_modified.size(); ++i) printf("M  %s\n", staged_modified[i].c_str());
			for (i = 0; i < staged_deleted.size(); ++i) printf("D  %s\n", staged_deleted[i].c_str());
			for (i = 0; i < unstaged.size(); ++i) printf(" M %s\n", unstaged[i].c_str());
			for (i = 0; i < untracked.size(); ++i) printf("?? %s\n", untracked[i].c_str());
			return 0;
		}
		printf("On branch %s\n", branch.c_str());
		if (unborn)
		{
			printf("\nNo commits yet\n");
		}
		if (!staged_new.empty() || !staged_modified.empty() || !staged_deleted.empty())
		{
			printf("\nChanges to be committed:\n");
			printf("  (use \"code_vcs restore --staged <file>...\" to unstage)\n");
			for (i = 0; i < staged_new.size(); ++i) printf("\tnew file:   %s\n", staged_new[i].c_str());
			for (i = 0; i < staged_modified.size(); ++i) printf("\tmodified:   %s\n", staged_modified[i].c_str());
			for (i = 0; i < staged_deleted.size(); ++i) printf("\tdeleted:    %s\n", staged_deleted[i].c_str());
		}
		if (!unstaged.empty())
		{
			printf("\nChanges not staged for commit:\n");
			printf("  (use \"code_vcs add <file>...\" to update what will be committed)\n");
			printf("  (use \"code_vcs restore <file>...\" to discard changes in working directory)\n");
			for (i = 0; i < unstaged.size(); ++i) printf("\tmodified:   %s\n", unstaged[i].c_str());
		}
		if (!untracked.empty())
		{
			printf("\nUntracked files:\n");
			printf("  (use \"code_vcs add <file>...\" to include in what will be committed)\n");
			for (i = 0; i < untracked.size(); ++i) printf("\t%s\n", untracked[i].c_str());
		}
		if (staged_new.empty() && staged_modified.empty() && staged_deleted.empty())
		{
			if (unstaged.empty() && untracked.empty())
			{
				printf("\nnothing to commit, working tree clean\n");
			}
			else if (!unstaged.empty())
			{
				printf("\nno changes added to commit (use \"code_vcs add\" and/or \"code_vcs commit -a\")\n");
			}
			else
			{
				printf("\nnothing added to commit but untracked files present (use \"code_vcs add\" to track)\n");
			}
		}
		return 0;
	}

	//"vcs_log sha=<oid> tree=<oid> parents=N author=<text> date=<epoch> subject=<text>"
	static std::string gitfmt_log_field(const std::string &line, const char *begin_key,
		const char *end_key)
	{
		std::string begin = std::string(" ") + begin_key + "=";
		size_t pos = line.find(begin);
		size_t start;
		size_t end;

		if (pos == std::string::npos) return std::string();
		start = pos + begin.size();
		end = line.find(std::string(" ") + end_key + "=", start);
		return line.substr(start, end == std::string::npos ? std::string::npos : end - start);
	}

	static std::string gitfmt_log_date(long long epoch)
	{
		time_t t = (time_t)epoch;
		struct tm tmv;
		char out[64];
		static const char *months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug",
			"Sep", "Oct", "Nov", "Dec" };
		static const char *days[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };

#if WINDOWS_OS
		if (gmtime_s(&tmv, &t) != 0) return std::string();
#else
		if (gmtime_r(&t, &tmv) == nullptr) return std::string();
#endif
		snprintf(out, sizeof(out), "%s %s %d %02d:%02d:%02d %d +0000",
			days[tmv.tm_wday % 7], months[tmv.tm_mon % 12], tmv.tm_mday, tmv.tm_hour,
			tmv.tm_min, tmv.tm_sec, tmv.tm_year + 1900);
		return std::string(out);
	}

	int Ccode_vcs_gitfmt::git_log(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> machine_args;
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		std::string subject;
		unsigned long long limit = 0;
		bool oneline = false;
		bool have_limit = false;
		unsigned long long shown = 0;
		size_t i;
		int saved_fd;
		int rc;

		for (i = 0; i < args.size(); ++i)
		{
			if (args[i] == "--oneline")
			{
				oneline = true;
				continue;
			}
			if (args[i] == "--max-count" || args[i] == "-n")
			{
				if (i + 1 < args.size())
				{
					char *end = nullptr;
					unsigned long long v;

					if (args[i + 1].empty() || args[i + 1][0] == '-') return -1;
					errno = 0;
					v = strtoull(args[i + 1].c_str(), &end, 10);
					if (end == args[i + 1].c_str() || *end != '\0' || errno == ERANGE) return -1;
					limit = v;
					have_limit = true;
					++i;
				}
				continue;
			}
			machine_args.push_back(args[i]);
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.rev.cmd_log(args, vcs);
		rc = vcs.rev.cmd_log(machine_args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			std::string sha;
			std::string author;
			std::string date;
			std::string parents;

			if (lines[i].compare(0, 12, "vcs_log sha=") != 0) continue;
			if (have_limit && shown >= limit) break;
			sha = gitfmt_log_field(lines[i], "sha", "tree");
			author = gitfmt_log_field(lines[i], "author", "date");
			date = gitfmt_log_field(lines[i], "date", "subject");
			parents = gitfmt_log_field(lines[i], "parents", "author");
			subject = gitfmt_log_field(lines[i], "subject", "!");
			if (oneline)
			{
				printf("%s %s\n", abbrev_oid(sha).c_str(), subject.c_str());
			}
			else
			{
				printf("commit %s\n", sha.c_str());
				printf("Author: %s\n", author.empty() ? "iwant <iwant@localhost>" : author.c_str());
				printf("Date:   %s\n", gitfmt_log_date(atoll(date.c_str())).c_str());
				printf("\n    %s\n\n", subject.c_str());
			}
			++shown;
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_branch(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		size_t i;
		int saved_fd;
		int rc;
		bool current;

		if (args.size() > 1)
		{
			// create/delete: run the command silently; round P173 renders listing only
			if (this->capture_begin(path, saved_fd) != 0) return vcs.branch.cmd_branch(args, vcs);
			rc = vcs.branch.cmd_branch(args, vcs);
			capture_discard(saved_fd, path);
			return rc;
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.branch.cmd_branch(args, vcs);
		rc = vcs.branch.cmd_branch(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			std::vector<std::string> parts;
			size_t begin = 0;

			if (lines[i].compare(0, 16, "vcs_branch_line ") != 0) continue;
			while (begin <= lines[i].size())
			{
				size_t end = lines[i].find(' ', begin);

				parts.push_back(lines[i].substr(begin, end == std::string::npos ? std::string::npos : end - begin));
				if (end == std::string::npos) break;
				begin = end + 1;
			}
			current = !parts.empty() && parts.back() == "*";
			printf("%s%s\n", current ? "* " : "  ", parts.size() > 1 ? parts[1].c_str() : "");
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_tag(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		size_t i;
		int saved_fd;
		int rc;

		if (args.size() > 1)
		{
			if (this->capture_begin(path, saved_fd) != 0) return vcs.branch.cmd_tag(args, vcs);
			rc = vcs.branch.cmd_tag(args, vcs);
			capture_discard(saved_fd, path);
			return rc;
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.branch.cmd_tag(args, vcs);
		rc = vcs.branch.cmd_tag(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, 13, "vcs_tag_line ") != 0) continue;
			{
				size_t space = lines[i].find(' ', 13);

				printf("%s\n", lines[i].substr(13, space == std::string::npos ? std::string::npos : space - 13).c_str());
			}
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_rev_list(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		bool oneline = false;
		size_t i;
		int saved_fd;
		int rc;

		{
			std::vector<std::string> machine_args;

			for (i = 0; i < args.size(); ++i)
			{
				if (args[i] == "--oneline")
				{
					oneline = true;
					continue;
				}
				machine_args.push_back(args[i]);
			}
			if (this->capture_begin(path, saved_fd) != 0) return vcs.rev.cmd_rev_list(args, vcs);
			rc = vcs.rev.cmd_rev_list(machine_args, vcs);
			capture_end(saved_fd, path, out);
		}
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, 18, "vcs_rev_list_line ") != 0) continue;
			{
				std::string oid = lines[i].substr(18);

				code_vcs_trim(oid);
				printf("%s\n", oneline ? abbrev_oid(oid).c_str() : oid.c_str());
			}
		}
		return 0;
	}


	static bool gitfmt_has_arg(const std::vector<std::string> &args, const char *name)
	{
		size_t i;

		for (i = 0; i < args.size(); ++i)
		{
			if (args[i] == name) return true;
		}
		return false;
	}

	//"vcs_xxx=key=value" style lines: field value of the first line with the prefix
	static std::string gitfmt_line_field(const std::string &text, const char *prefix,
		const char *key)
	{
		std::vector<std::string> lines;
		size_t i;

		gitfmt_split_lines(text, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, strlen(prefix), prefix) == 0) return gitfmt_field(lines[i], key);
		}
		return std::string();
	}

	static void gitfmt_paths_after(const std::string &text, const char *prefix,
		std::vector<std::string> &paths)
	{
		std::vector<std::string> lines;
		size_t i;

		paths.clear();
		gitfmt_split_lines(text, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, strlen(prefix), prefix) != 0) continue;
			{
				std::string path = lines[i].substr(strlen(prefix));

				code_vcs_trim(path);
				if (!path.empty()) paths.push_back(path);
			}
		}
	}

	//the subject of one commit from the machine log output (empty when not found)
	std::string Ccode_vcs_gitfmt::gitfmt_subject_of(Ccode_vcs &vcs, const std::string &oid)
	{
		std::vector<std::string> args;
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		size_t i;
		int saved_fd;
		int rc;

		args.push_back("log");
		if (this->capture_begin(path, saved_fd) != 0) return std::string();
		rc = vcs.rev.cmd_log(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return std::string();
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			std::string sha = gitfmt_log_field(lines[i], "sha", "tree");

			if (sha == oid) return gitfmt_log_field(lines[i], "subject", "!");
		}
		return std::string();
	}

	int Ccode_vcs_gitfmt::git_checkout(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string before;
		std::string path;
		std::string out;
		std::string target;
		std::string mode;
		std::string files;
		int saved_fd;
		int rc;
		bool unborn = false;

		vcs.find_repo();//publish repo_dir so the current branch is readable before the switch
		read_head_branch(before, unborn);
		(void)unborn;
		if (this->capture_begin(path, saved_fd) != 0) return vcs.work.cmd_checkout(args, vcs);
		rc = vcs.work.cmd_checkout(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		target = gitfmt_line_field(out, "vcs_checkout=ok", "target");
		mode = gitfmt_line_field(out, "vcs_checkout=ok", "mode");
		if (mode == "branch")
		{
			if (target == before) printf("Already on '%s'\n", target.c_str());
			else printf("Switched to branch '%s'\n", target.c_str());
		}
		else
		{
			printf("HEAD is now at %s\n", abbrev_oid(target).c_str());
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_merge(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> conflicts;
		std::string path;
		std::string out;
		std::string type;
		std::string from;
		std::string to;
		size_t i;
		int saved_fd;
		int rc;

		if (gitfmt_has_arg(args, "--abort") || gitfmt_has_arg(args, "--continue"))
		{
			if (this->capture_begin(path, saved_fd) != 0) return vcs.merge.cmd_merge(args, vcs);
			rc = vcs.merge.cmd_merge(args, vcs);
			capture_discard(saved_fd, path);
			return rc;
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.merge.cmd_merge(args, vcs);
		rc = vcs.merge.cmd_merge(args, vcs);
		capture_end(saved_fd, path, out);
		type = gitfmt_line_field(out, "vcs_merge=ok", "type");
		if (rc == 0)
		{
			if (type == "up-to-date")
			{
				printf("Already up to date.\n");
			}
			else if (type == "fast-forward")
			{
				from = gitfmt_line_field(out, "vcs_merge=ok", "from");
				to = gitfmt_line_field(out, "vcs_merge=ok", "to");
				printf("Updating %s..%s\n", abbrev_oid(from).c_str(), abbrev_oid(to).c_str());
				printf("Fast-forward\n");
			}
			else
			{
				printf("Merge made by the 'ort' strategy.\n");
			}
			return 0;
		}
		gitfmt_paths_after(out, "vcs_merge_conflict", conflicts);
		for (i = 0; i < conflicts.size(); ++i)
		{
			printf("Auto-merging %s\n", conflicts[i].c_str());
			printf("CONFLICT (content): Merge conflict in %s\n", conflicts[i].c_str());
		}
		if (!conflicts.empty())
		{
			printf("Automatic merge failed; fix conflicts and then commit the result.\n");
		}
		return rc;
	}

	int Ccode_vcs_gitfmt::git_cherry_pick(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> conflicts;
		std::string path;
		std::string out;
		std::string commit_oid;
		std::string source_oid;
		std::string subject;
		std::string branch;
		bool unborn = false;
		size_t i;
		int saved_fd;
		int rc;

		if (gitfmt_has_arg(args, "--abort") || gitfmt_has_arg(args, "--continue"))
		{
			if (this->capture_begin(path, saved_fd) != 0) return vcs.merge.cmd_cherry_pick(args, vcs);
			rc = vcs.merge.cmd_cherry_pick(args, vcs);
			capture_discard(saved_fd, path);
			return rc;
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.merge.cmd_cherry_pick(args, vcs);
		rc = vcs.merge.cmd_cherry_pick(args, vcs);
		capture_end(saved_fd, path, out);
		read_head_branch(branch, unborn);
		(void)unborn;
		(void)unborn;
		if (rc == 0)
		{
			commit_oid = gitfmt_line_field(out, "vcs_cherry_pick=ok", "commit");
			source_oid = gitfmt_line_field(out, "vcs_cherry_pick=ok", "source");
			subject = gitfmt_subject_of(vcs, source_oid);
			printf("[%s %s] %s\n", branch.empty() ? "master" : branch.c_str(),
				abbrev_oid(commit_oid).c_str(), subject.c_str());
			return 0;
		}
		gitfmt_paths_after(out, "vcs_cherry_pick_conflict", conflicts);
		for (i = 0; i < conflicts.size(); ++i)
		{
			printf("CONFLICT (content): Merge conflict in %s\n", conflicts[i].c_str());
		}
		if (!conflicts.empty()) printf("error: could not apply the picked commit\n");
		return rc;
	}

	int Ccode_vcs_gitfmt::git_rebase(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> conflicts;
		std::string path;
		std::string out;
		std::string type;
		std::string branch;
		bool unborn = false;
		size_t i;
		int saved_fd;
		int rc;

		if (gitfmt_has_arg(args, "--abort"))
		{
			if (this->capture_begin(path, saved_fd) != 0) return vcs.merge.cmd_rebase(args, vcs);
			rc = vcs.merge.cmd_rebase(args, vcs);
			capture_discard(saved_fd, path);
			return rc;
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.merge.cmd_rebase(args, vcs);
		rc = vcs.merge.cmd_rebase(args, vcs);
		capture_end(saved_fd, path, out);
		read_head_branch(branch, unborn);
		(void)unborn;
		(void)unborn;
		if (branch.empty()) branch = "master";
		type = gitfmt_line_field(out, "vcs_rebase=ok", "type");
		if (rc == 0)
		{
			if (type == "up-to-date")
			{
				printf("Current branch %s is up to date.\n", branch.c_str());
			}
			else if (type == "fast-forward")
			{
				printf("Fast-forwarded %s to %s.\n", branch.c_str(),
					abbrev_oid(gitfmt_line_field(out, "vcs_rebase=ok", "to")).c_str());
			}
			else
			{
				printf("Successfully rebased and updated refs/heads/%s.\n", branch.c_str());
			}
			return 0;
		}
		gitfmt_paths_after(out, "vcs_rebase_conflict", conflicts);
		for (i = 0; i < conflicts.size(); ++i)
		{
			printf("CONFLICT (content): Merge conflict in %s\n", conflicts[i].c_str());
		}
		if (!conflicts.empty())
		{
			printf("error: could not apply the rebased commit\n");
			printf("hint: Resolve all conflicts manually, mark them as resolved with\n");
			printf("hint: \"code_vcs add <conflicted_files>\", then run \"code_vcs rebase --continue\".\n");
		}
		return rc;
	}


	//"remote.<name>.url=<value>" from <repo>/.code/config (empty when absent)
	std::string Ccode_vcs_gitfmt::gitfmt_remote_url(const std::string &name)
	{
		std::string path;
		std::string text;
		std::string needle = "remote." + name + ".url=";
		size_t pos;

		if (!this->odb || this->repo_dir.empty()) return std::string();
		path = code_vcs_join(this->repo_dir, "config");
		if (this->odb->read_text(path, text, 65536) != 0) return std::string();
		pos = text.find(needle);
		if (pos == std::string::npos) return std::string();
		pos += needle.size();
		{
			size_t end = text.find('\n', pos);
			std::string value = text.substr(pos, end == std::string::npos ? std::string::npos : end - pos);

			code_vcs_trim(value);
			return value;
		}
	}

	int Ccode_vcs_gitfmt::git_remote(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		bool verbose = gitfmt_has_arg(args, "-v") || gitfmt_has_arg(args, "--verbose");
		size_t i;
		int saved_fd;
		int rc;

		if (args.size() > 1 && !verbose)
		{
			//add/remove: git prints nothing on success
			if (this->capture_begin(path, saved_fd) != 0) return vcs.remote.cmd_remote(args, vcs);
			rc = vcs.remote.cmd_remote(args, vcs);
			capture_discard(saved_fd, path);
			return rc;
		}
		{
			std::vector<std::string> machine_args;

			machine_args.push_back("remote");
			if (this->capture_begin(path, saved_fd) != 0) return vcs.remote.cmd_remote(args, vcs);
			rc = vcs.remote.cmd_remote(machine_args, vcs);
			capture_end(saved_fd, path, out);
		}
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, 16, "vcs_remote_line ") != 0) continue;
			{
				std::string rest = lines[i].substr(16);
				size_t space = rest.find(' ');
				std::string name = rest.substr(0, space);
				std::string url = space == std::string::npos ? std::string() : rest.substr(space + 1);

				if (verbose)
				{
					printf("%s\t%s (fetch)\n", name.c_str(), url.c_str());
					printf("%s\t%s (push)\n", name.c_str(), url.c_str());
				}
				else
				{
					printf("%s\n", name.c_str());
				}
			}
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_clone(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		std::string dir;
		int saved_fd;
		int rc;

		if (args.size() >= 3) dir = args[args.size() - 1];
		printf("Cloning into '%s'...\n", dir.c_str());
		if (this->capture_begin(path, saved_fd) != 0) return vcs.remote.cmd_clone(args, vcs);
		rc = vcs.remote.cmd_clone(args, vcs);
		capture_discard(saved_fd, path);
		if (rc != 0) return rc;
		printf("done.\n");
		return 0;
	}

	int Ccode_vcs_gitfmt::git_fetch(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::map<std::string, std::string> before;
		std::map<std::string, std::string> after;
		std::map<std::string, std::string> tags_before;
		std::map<std::string, std::string> tags_after;
		std::map<std::string, std::string>::const_iterator it;
		std::vector<std::string> prune_lines;
		std::vector<std::string> out_lines;
		std::string name;
		std::string url;
		std::string path;
		std::string out;
		std::string objects;
		size_t i;
		int saved_fd;
		int rc;

		for (i = 1; i < args.size(); ++i)
		{
			if (!args[i].empty() && args[i][0] == '-') continue;
			name = args[i];
			break;
		}
		vcs.find_repo();
		if (!name.empty())
		{
			this->refs->list_refs("refs/remotes/" + name, before);
			this->refs->list_refs("refs/tags", tags_before);
			url = this->gitfmt_remote_url(name);
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.remote.cmd_fetch(args, vcs);
		rc = vcs.remote.cmd_fetch(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		if (name.empty()) return 0;
		this->refs->list_refs("refs/remotes/" + name, after);
		this->refs->list_refs("refs/tags", tags_after);
		gitfmt_paths_after(out, "vcs_fetch_prune_line ", prune_lines);
		objects = gitfmt_line_field(out, "vcs_fetch=ok", "objects");
		//git fetch stays silent when the remote brings nothing new
		if (!prune_lines.empty() || (objects != "0" && !objects.empty()))
		{
			out_lines.push_back("From " + url);
		}
		for (it = after.begin(); it != after.end(); ++it)
		{
			std::string branch = it->first.substr(it->first.rfind('/') + 1);
			std::map<std::string, std::string>::const_iterator old = before.find(it->first);

			if (old == before.end())
			{
				out_lines.push_back(" * [new branch]      " + branch + " -> " + name + "/" + branch);
			}
			else if (old->second != it->second)
			{
				out_lines.push_back("   " + abbrev_oid(old->second) + ".." + abbrev_oid(it->second) +
					"  " + branch + " -> " + name + "/" + branch);
			}
		}
		for (it = tags_after.begin(); it != tags_after.end(); ++it)
		{
			if (tags_before.find(it->first) == tags_before.end())
			{
				out_lines.push_back(" * [new tag]         " + it->first + " -> " + it->first);
			}
		}
		for (i = 0; i < prune_lines.size(); ++i)
		{
			out_lines.push_back(" - [deleted]         (none)     -> " + prune_lines[i]);
		}
		for (i = 0; i < out_lines.size(); ++i) printf("%s\n", out_lines[i].c_str());
		return 0;
	}

	int Ccode_vcs_gitfmt::git_push(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> ref_lines;
		std::string name;
		std::string url;
		std::string path;
		std::string out;
		std::string branch;
		std::string from;
		std::string to;
		size_t i;
		int saved_fd;
		int rc;
		bool printed = false;

		for (i = 1; i < args.size(); ++i)
		{
			if (!args[i].empty() && args[i][0] == '-') continue;
			name = args[i];
			if (i + 1 < args.size() && args[i + 1][0] != '-') branch = args[i + 1];
			break;
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.remote.cmd_push(args, vcs);
		rc = vcs.remote.cmd_push(args, vcs);
		capture_end(saved_fd, path, out);
		vcs.find_repo();
		url = this->gitfmt_remote_url(name);
		printf("To %s\n", url.c_str());
		gitfmt_split_lines(out, ref_lines);
		for (i = 0; i < ref_lines.size(); ++i)
		{
			const std::string &line = ref_lines[i];

			if (line.compare(0, 19, "vcs_push_ref=ok branch") == 0 || line.compare(0, 18, "vcs_push_ref=ok tag") == 0)
			{
				std::string item = gitfmt_field(line, "branch");
				std::string from_oid = gitfmt_field(line, "from");
				std::string to_oid = gitfmt_field(line, "to");

				if (item.empty()) item = gitfmt_field(line, "tag");
				if (from_oid == "none" || from_oid.empty())
				{
					printf(" * [new branch]      %s -> %s\n", item.c_str(), item.c_str());
				}
				else if (from_oid != to_oid)
				{
					printf("   %s..%s  %s -> %s\n", abbrev_oid(from_oid).c_str(),
						abbrev_oid(to_oid).c_str(), item.c_str(), item.c_str());
				}
				printed = true;
			}
			else if (line.compare(0, 9, "vcs_push=") == 0)
			{
				from = gitfmt_field(line, "from");
				to = gitfmt_field(line, "to");
				if (!branch.empty() && from == to)
				{
					printf("Everything up-to-date\n");
					printed = true;
					continue;
				}
				if (!branch.empty() && (from == "none" || from.empty()))
				{
					printf(" * [new branch]      %s -> %s\n", branch.c_str(), branch.c_str());
					printed = true;
				}
				else if (!branch.empty() && from != to)
				{
					printf("   %s..%s  %s -> %s\n", abbrev_oid(from).c_str(),
						abbrev_oid(to).c_str(), branch.c_str(), branch.c_str());
					printed = true;
				}
			}
		}
		if (!printed && rc == 0 && branch.empty()) return 0;
		return rc;
	}

	int Ccode_vcs_gitfmt::git_reflog(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		unsigned int index = 0;
		size_t i;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.history.cmd_reflog(args, vcs);
		rc = vcs.history.cmd_reflog(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, 16, "vcs_reflog_line ") != 0) continue;
			{
				std::string rest = lines[i].substr(16);
				std::vector<std::string> parts;
				size_t begin = 0;
				size_t pos;
				std::string new_oid;
				std::string message;

				while (begin <= rest.size())
				{
					pos = rest.find(' ', begin);
					parts.push_back(rest.substr(begin, pos == std::string::npos ? std::string::npos : pos - begin));
					if (pos == std::string::npos) break;
					begin = pos + 1;
				}
				if (parts.size() < 2) continue;
				new_oid = parts[1];
				{
					size_t msg_pos = rest.find(" +0800 ");
					if (msg_pos == std::string::npos) msg_pos = rest.find(" +0000 ");
					if (msg_pos == std::string::npos) continue;
					message = rest.substr(msg_pos + 7);
				}
				printf("%s HEAD@{%u}: %s\n", abbrev_oid(new_oid).c_str(), index, message.c_str());
				++index;
			}
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_reset(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		std::string mode;
		std::string target;
		std::string subject;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.history.cmd_reset(args, vcs);
		rc = vcs.history.cmd_reset(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		mode = gitfmt_line_field(out, "vcs_reset=ok", "mode");
		target = gitfmt_line_field(out, "vcs_reset=ok", "target");
		if (mode == "hard")
		{
			subject = gitfmt_subject_of(vcs, target);
			if (subject.empty()) printf("HEAD is now at %s\n", abbrev_oid(target).c_str());
			else printf("HEAD is now at %s %s\n", abbrev_oid(target).c_str(), subject.c_str());
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::stderr_begin(int &saved_fd)
	{
		fflush(stderr);
		saved_fd = CODE_VCS_GITFMT_DUP(2);
		if (saved_fd < 0) return 1;
#if WINDOWS_OS
		if (freopen("NUL", "w", stderr) == nullptr)
#else
		if (freopen("/dev/null", "w", stderr) == nullptr)
#endif
		{
			CODE_VCS_GITFMT_CLOSE(saved_fd);
			return 1;
		}
		return 0;
	}

	void Ccode_vcs_gitfmt::stderr_end(int saved_fd)
	{
		fflush(stderr);
		CODE_VCS_GITFMT_DUP2(saved_fd, 2);
		CODE_VCS_GITFMT_CLOSE(saved_fd);
	}

	int Ccode_vcs_gitfmt::git_hash_object(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		std::string oid;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.object.cmd_hash_object(args, vcs);
		rc = vcs.object.cmd_hash_object(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		oid = gitfmt_line_field(out, "vcs_hash=ok", "sha256");
		printf("%s\n", oid.c_str());
		return 0;
	}

	int Ccode_vcs_gitfmt::git_cat_file(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		std::vector<std::string> lines;
		size_t i;
		int saved_fd;
		int saved_err;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.object.cmd_cat_file(args, vcs);
		this->stderr_begin(saved_err);
		rc = vcs.object.cmd_cat_file(args, vcs);
		capture_end(saved_fd, path, out);
		this->stderr_end(saved_err);
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		if (gitfmt_has_arg(args, "-t"))
		{
			for (i = 0; i < lines.size(); ++i)
			{
				if (lines[i].compare(0, 9, "vcs_type=") == 0)
				{
					printf("%s\n", lines[i].substr(9).c_str());
					return 0;
				}
			}
			return 0;
		}
		if (gitfmt_has_arg(args, "-p"))
		{
			if (!out.empty()) fwrite(out.data(), 1, out.size(), stdout);
			return 0;
		}
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, 8, "vcs_cat=") == 0) continue;
			printf("%s\n", lines[i].c_str());
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_rev_parse(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> machine_args;
		std::string path;
		std::string out;
		std::string oid;
		bool abbreviate = false;
		size_t i;
		int saved_fd;
		int rc;

		for (i = 0; i < args.size(); ++i)
		{
			if (args[i] == "--short") { abbreviate = true; continue; }
			machine_args.push_back(args[i]);
		}
		if (this->capture_begin(path, saved_fd) != 0) return vcs.rev.cmd_rev_parse(args, vcs);
		rc = vcs.rev.cmd_rev_parse(machine_args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		oid = gitfmt_line_field(out, "vcs_rev=", "vcs_rev");
		if (oid.empty())
		{
			std::vector<std::string> lines;

			gitfmt_split_lines(out, lines);
			for (i = 0; i < lines.size(); ++i)
			{
				if (lines[i].compare(0, 8, "vcs_rev=") == 0)
				{
					oid = lines[i].substr(8);
					break;
				}
			}
		}
		printf("%s\n", abbreviate ? abbrev_oid(oid).c_str() : oid.c_str());
		return 0;
	}

	int Ccode_vcs_gitfmt::git_ls_files(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		bool stage_mode = false;
		size_t i;
		int saved_fd;
		int rc;

		{
			std::vector<std::string> machine_args;

			for (i = 0; i < args.size(); ++i)
			{
				if (args[i] == "--stage" || args[i] == "-s") { stage_mode = true; continue; }
				machine_args.push_back(args[i]);
			}
			if (this->capture_begin(path, saved_fd) != 0) return vcs.repo.cmd_ls_files(args, vcs);
			rc = vcs.repo.cmd_ls_files(machine_args, vcs);
			capture_end(saved_fd, path, out);
		}
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, 18, "vcs_ls_files_line ") != 0) continue;
			{
				std::vector<std::string> parts;
				size_t begin = 18;
				size_t pos;

				while (begin <= lines[i].size())
				{
					pos = lines[i].find(' ', begin);
					parts.push_back(lines[i].substr(begin, pos == std::string::npos ? std::string::npos : pos - begin));
					if (pos == std::string::npos) break;
					begin = pos + 1;
				}
				if (parts.size() < 2) continue;
				if (stage_mode && parts.size() >= 4)
				{
					printf("%s %s %s\t%s\n", parts[0].c_str(), parts[1].c_str(), parts[2].c_str(),
						parts[3].c_str());
				}
				else if (stage_mode)
				{
					printf("%s %s 0\t%s\n", parts[0].c_str(), parts[1].c_str(), parts[2].c_str());
				}
				else
				{
					printf("%s\n", parts[parts.size() - 1].c_str());
				}
			}
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_read_tree(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.repo.cmd_read_tree(args, vcs);
		rc = vcs.repo.cmd_read_tree(args, vcs);
		capture_discard(saved_fd, path);
		return rc;
	}

	int Ccode_vcs_gitfmt::git_write_tree(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		std::string tree;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.object.cmd_write_tree(args, vcs);
		rc = vcs.object.cmd_write_tree(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		tree = gitfmt_line_field(out, "vcs_write_tree=ok", "tree");
		printf("%s\n", tree.c_str());
		return 0;
	}

	int Ccode_vcs_gitfmt::git_gc(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.gc.cmd_gc(args, vcs);
		rc = vcs.gc.cmd_gc(args, vcs);
		capture_discard(saved_fd, path);
		return rc;
	}

	int Ccode_vcs_gitfmt::git_pack(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.pack.cmd_pack(args, vcs);
		rc = vcs.pack.cmd_pack(args, vcs);
		capture_discard(saved_fd, path);
		return rc;
	}

	int Ccode_vcs_gitfmt::git_unpack(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.pack.cmd_unpack(args, vcs);
		rc = vcs.pack.cmd_unpack(args, vcs);
		capture_discard(saved_fd, path);
		return rc;
	}

	int Ccode_vcs_gitfmt::git_verify(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.pack.cmd_verify(args, vcs);
		rc = vcs.pack.cmd_verify(args, vcs);
		capture_discard(saved_fd, path);
		return rc;
	}

	int Ccode_vcs_gitfmt::git_repack(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.pack.cmd_repack(args, vcs);
		rc = vcs.pack.cmd_repack(args, vcs);
		capture_discard(saved_fd, path);
		return rc;
	}

	int Ccode_vcs_gitfmt::git_pack_refs(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::string path;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.branch.cmd_pack_refs(args, vcs);
		rc = vcs.branch.cmd_pack_refs(args, vcs);
		capture_discard(saved_fd, path);
		return rc;
	}

	int Ccode_vcs_gitfmt::git_submodule(std::vector<std::string> &args, Ccode_vcs &vcs)
	{
		std::vector<std::string> lines;
		std::string path;
		std::string out;
		size_t i;
		int saved_fd;
		int rc;

		if (this->capture_begin(path, saved_fd) != 0) return vcs.submodule.cmd_submodule(args, vcs);
		rc = vcs.submodule.cmd_submodule(args, vcs);
		capture_end(saved_fd, path, out);
		if (rc != 0) return rc;
		gitfmt_split_lines(out, lines);
		for (i = 0; i < lines.size(); ++i)
		{
			if (lines[i].compare(0, 19, "vcs_submodule_line ") != 0) continue;
			{
				std::string rest = lines[i].substr(19);
				size_t first = rest.find(' ');
				size_t second = first == std::string::npos ? std::string::npos : rest.find(' ', first + 1);
				std::string module_path = second == std::string::npos ? rest.substr(first + 1) : rest.substr(first + 1, second - first - 1);

				printf("%s\n", module_path.c_str());
			}
		}
		return 0;
	}

	int Ccode_vcs_gitfmt::git_help(Ccode_vcs &vcs)
	{
		std::string path;
		std::string out;
		int saved_fd;
		int rc;
		bool saved_enabled = vcs.gitfmt.enabled;

		vcs.gitfmt.enabled = false;//capture the machine usage table once
		if (this->capture_begin(path, saved_fd) != 0)
		{
			vcs.gitfmt.enabled = saved_enabled;
			return vcs.cmd_help();
		}
		rc = vcs.cmd_help();
		capture_end(saved_fd, path, out);
		vcs.gitfmt.enabled = saved_enabled;
		if (rc != 0) return rc;
		if (!out.empty()) fwrite(out.data(), 1, out.size(), stdout);
		return 0;
	}


}
