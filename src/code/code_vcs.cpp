#include "code_vcs.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

#define CODE_VCS_MAX_MESSAGE ((size_t)(1024*1024))//commit message limit
#define CODE_VCS_DIFF_MAX ((size_t)(16*1024*1024))//diff skips a file whose side is larger
#define CODE_VCS_DIFF_MAX_LINES 200//changed output lines per file (cap, not counted as result)
#define CODE_VCS_DIFF_SIDE_LINES (CODE_VCS_DIFF_MAX_LINES / 2)//'-' / '+' output lines per file
#define CODE_VCS_HEAD_DEFAULT "ref: refs/heads/master\n"
#define CODE_VCS_COMMIT_USAGE \
	"usage: commit -m <message> [--author <name <email>>] [--date \"<unix> <tz>\"] [-a]"
#define CODE_VCS_MERGE_USAGE \
	"usage: merge <branch-or-oid> [--ff-only] [--no-ff] [-m <message>] [--no-markers] | merge --abort | merge --continue"
#define CODE_VCS_MERGE_MAX_LINES 20000//line cap of one three-way merge side
#define CODE_VCS_MERGE_MAX_CELLS 4000000//LCS table cap (base lines * side lines)
#define CODE_VCS_MERGE_MAX_WALK 1000000//ancestor walk visit cap
#define CODE_VCS_MERGE_HEAD_FILE "MERGE_HEAD"//<repo>/.code/MERGE_HEAD holds the target commit oid
#define CODE_VCS_MERGE_MSG_FILE "MERGE_MSG"//<repo>/.code/MERGE_MSG holds the merge commit message
#define CODE_VCS_MERGE_NAME_FILE "MERGE_NAME"//<repo>/.code/MERGE_NAME holds the merge target name
#define CODE_VCS_MERGE_SHORT_OID 12//hex digits of the fallback "Merge <short oid>" label
#define CODE_VCS_MERGE_SIMPLIFY_GAP 3//git xdl_simplify_non_conflicts: gap <= 3 lines merges conflicts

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
static bool code_vcs_path_split(const std::string &path, std::vector<std::string> &parts)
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
static bool code_vcs_is_repo_internal_path(const std::string &path)
{
	return path == ".code" || (path.size() > 6 && path.compare(0, 6, ".code/") == 0);
}

//a tree-entry path is only safe for checkout when it splits into valid components and does
//not smuggle a native separator into a name (tree names are raw bytes; '/' was already
//rejected by flatten_tree, a backslash matters on Windows)
static bool code_vcs_is_safe_worktree_path(const std::string &path)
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
static bool code_vcs_is_checkout_skipped_path(const std::string &path)
{
	return code_vcs_is_repo_internal_path(path) || !code_vcs_is_safe_worktree_path(path);
}

//prepare a flattened tree file map for materialization: never write .code internals and
//refuse a tree name that would escape the work tree (e.g. '\\' smuggled into a name)
static int code_vcs_filter_tree_files(std::map<std::string, std::string> &files)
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

//longest common subsequence from base to one side: match[i] is the side index of the
//line matched to base line i, -1 when that base line was removed. 0 on success, 1 when
//the table would exceed the merge caps (the caller then falls back to prefix/suffix).
static int code_vcs_lcs_match(const std::vector<std::string> &base,
	const std::vector<std::string> &side, std::vector<int> &match)
{
	size_t n = base.size();
	size_t m = side.size();
	std::vector<unsigned short> table;
	size_t i;
	size_t j;

	match.assign(n, -1);
	if (n == 0 || m == 0) return 0;
	if (n > CODE_VCS_MERGE_MAX_LINES || m > CODE_VCS_MERGE_MAX_LINES) return 1;
	if (n > CODE_VCS_MERGE_MAX_CELLS / m) return 1;
	table.assign((n + 1) * (m + 1), 0);
	for (i = n; i > 0; --i)
	{
		size_t bi = i - 1;
		for (j = m; j > 0; --j)
		{
			size_t sj = j - 1;
			unsigned short value;

			if (base[bi] == side[sj])
			{
				value = (unsigned short)(table[(bi + 1) * (m + 1) + (sj + 1)] + 1);
			}
			else
			{
				unsigned short down = table[(bi + 1) * (m + 1) + sj];
				unsigned short right = table[bi * (m + 1) + (sj + 1)];
				value = down >= right ? down : right;
			}
			table[bi * (m + 1) + sj] = value;
		}
	}
	i = 0;
	j = 0;
	while (i < n && j < m)
	{
		if (base[i] == side[j] && table[i * (m + 1) + j] == table[(i + 1) * (m + 1) + (j + 1)] + 1)
		{
			match[i] = (int)j;
			++i;
			++j;
		}
		else if (table[(i + 1) * (m + 1) + j] >= table[i * (m + 1) + (j + 1)])
		{
			++i;
		}
		else
		{
			++j;
		}
	}
	return 0;
}

//fallback for oversized files: only a common prefix and suffix are matched, so any
//interior base line stays unmatched and both interior edits are compared as one segment
static void code_vcs_prefix_suffix_match(const std::vector<std::string> &base,
	const std::vector<std::string> &side, std::vector<int> &match)
{
	size_t n = base.size();
	size_t m = side.size();
	size_t prefix = 0;
	size_t suffix = 0;
	size_t k;

	match.assign(n, -1);
	while (prefix < n && prefix < m && base[prefix] == side[prefix]) ++prefix;
	while (suffix < n - prefix && suffix < m - prefix &&
		base[n - 1 - suffix] == side[m - 1 - suffix]) ++suffix;
	for (k = 0; k < prefix; ++k) match[k] = (int)k;
	for (k = 0; k < suffix; ++k) match[n - 1 - k] = (int)(m - 1 - k);
}

//append one resolved line segment to the merged line list
static void code_vcs_append_segment(const std::vector<std::string> &segment,
	std::vector<std::string> &out)
{
	out.insert(out.end(), segment.begin(), segment.end());
}

//resolve one gap between two anchors of the three-way line merge; false means conflict
static bool code_vcs_merge_segment(const std::vector<std::string> &base_segment,
	const std::vector<std::string> &ours_segment, const std::vector<std::string> &theirs_segment,
	std::vector<std::string> &out)
{
	if (ours_segment == theirs_segment)
	{
		code_vcs_append_segment(ours_segment, out);
		return true;
	}
	if (ours_segment == base_segment)
	{
		code_vcs_append_segment(theirs_segment, out);
		return true;
	}
	if (theirs_segment == base_segment)
	{
		code_vcs_append_segment(ours_segment, out);
		return true;
	}
	return false;
}

//three-way line merge of three blob payloads: 0 merged into out, 1 conflict (out empty),
//-1 merged result larger than the object limit. A side with a NUL byte is binary and
//never line-merged, so two different binary blobs stay a conflict; the trailing-newline
//convention of the file is merged like any other changed value.
static int code_vcs_merge3(const std::vector<unsigned char> &base,
	const std::vector<unsigned char> &ours, const std::vector<unsigned char> &theirs,
	std::vector<unsigned char> &out)
{
	code_vcs_text_lines base_text;
	code_vcs_text_lines ours_text;
	code_vcs_text_lines theirs_text;
	std::vector<int> base_ours;
	std::vector<int> base_theirs;
	std::vector<std::string> merged;
	bool newline = false;
	bool clean = true;
	size_t bi = 0;
	size_t oi = 0;
	size_t ti = 0;
	size_t anchor;
	size_t k;
	std::string text;

	out.clear();
	if (code_vcs_payload_binary(base) || code_vcs_payload_binary(ours) ||
		code_vcs_payload_binary(theirs))
	{
		return 1;
	}
	if (base.size() > CODE_VCS_MAX_FILE || ours.size() > CODE_VCS_MAX_FILE ||
		theirs.size() > CODE_VCS_MAX_FILE)
	{
		return 1;
	}
	code_vcs_split_text_lines(base, base_text);
	code_vcs_split_text_lines(ours, ours_text);
	code_vcs_split_text_lines(theirs, theirs_text);
	if (code_vcs_lcs_match(base_text.lines, ours_text.lines, base_ours) != 0)
	{
		code_vcs_prefix_suffix_match(base_text.lines, ours_text.lines, base_ours);
	}
	if (code_vcs_lcs_match(base_text.lines, theirs_text.lines, base_theirs) != 0)
	{
		code_vcs_prefix_suffix_match(base_text.lines, theirs_text.lines, base_theirs);
	}
	for (anchor = 0; anchor < base_text.lines.size(); ++anchor)
	{
		std::vector<std::string> base_segment;
		std::vector<std::string> ours_segment;
		std::vector<std::string> theirs_segment;

		if (base_ours[anchor] < 0 || base_theirs[anchor] < 0) continue;//gap end, not an anchor
		if ((size_t)base_ours[anchor] < oi || (size_t)base_theirs[anchor] < ti) continue;
		base_segment.assign(base_text.lines.begin() + bi, base_text.lines.begin() + anchor);
		ours_segment.assign(ours_text.lines.begin() + oi,
			ours_text.lines.begin() + base_ours[anchor]);
		theirs_segment.assign(theirs_text.lines.begin() + ti,
			theirs_text.lines.begin() + base_theirs[anchor]);
		if (!code_vcs_merge_segment(base_segment, ours_segment, theirs_segment, merged))
		{
			clean = false;
			break;
		}
		merged.push_back(base_text.lines[anchor]);
		bi = anchor + 1;
		oi = (size_t)base_ours[anchor] + 1;
		ti = (size_t)base_theirs[anchor] + 1;
	}
	if (clean)
	{
		std::vector<std::string> base_segment;
		std::vector<std::string> ours_segment;
		std::vector<std::string> theirs_segment;

		base_segment.assign(base_text.lines.begin() + bi, base_text.lines.end());
		ours_segment.assign(ours_text.lines.begin() + oi, ours_text.lines.end());
		theirs_segment.assign(theirs_text.lines.begin() + ti, theirs_text.lines.end());
		if (!code_vcs_merge_segment(base_segment, ours_segment, theirs_segment, merged))
		{
			clean = false;
		}
	}
	if (!clean)
	{
		out.clear();
		return 1;
	}
	if (ours_text.newline == theirs_text.newline) newline = ours_text.newline;
	else if (ours_text.newline == base_text.newline) newline = theirs_text.newline;
	else if (theirs_text.newline == base_text.newline) newline = ours_text.newline;
	else
	{
		out.clear();
		return 1;
	}
	//reassemble: lines separated by '\n' plus the trailing newline when one is kept
	for (k = 0; k < merged.size(); ++k)
	{
		if (k > 0) text += '\n';
		text += merged[k];
	}
	if (newline) text += '\n';
	if (text.size() > CODE_VCS_MAX_FILE)
	{
		out.clear();
		return -1;
	}
	out.assign(text.begin(), text.end());
	return 0;
}

// ---------------------------------------------------------------------------
// P113 conflict markers: a port of git xdiff's three-way merge (xdl_do_merge at
// XDL_MERGE_ZEALOUS level, the level `git merge` uses). The P110 merge above only
// answers clean/conflict; this engine tells the marker writer how git groups hunks:
// changes that overlap in the base become one conflict, a conflict hunk is refined
// by diffing the two sides, and two conflicts separated by at most 3 non-conflicting
// lines are merged into one marker block. Only the stdio-free line lists are kept.
// ---------------------------------------------------------------------------

//one change hunk of a two-way line diff: from [i1, i1+chg1) to [i2, i2+chg2)
struct code_vcs_merge_change
{
	long long i1;
	long long chg1;
	long long i2;
	long long chg2;
};

//one merged region: mode 0 conflict, 1 take ours, 2 take theirs, 3 take both,
//4 identical (the lines were already copied as part of the next region's prefix)
struct code_vcs_merge_region
{
	long long i0;//base preimage range (kept for a future diff3 style)
	long long chg0;
	long long i1;//ours postimage range
	long long chg1;
	long long i2;//theirs postimage range
	long long chg2;
	int mode;
};

//build the change script of a two-way line diff; the same LCS (and the same
//oversized fallback) as the P110 merge keeps both line engines consistent
static void code_vcs_merge_script(const std::vector<std::string> &from,
	const std::vector<std::string> &to, std::vector<code_vcs_merge_change> &script)
{
	std::vector<int> match;
	size_t n = from.size();
	size_t m = to.size();
	size_t b = 0;
	size_t s = 0;
	size_t i;

	script.clear();
	if (code_vcs_lcs_match(from, to, match) != 0)
	{
		code_vcs_prefix_suffix_match(from, to, match);
	}
	for (i = 0; i < n; ++i)
	{
		size_t j;

		if (match[i] < 0) continue;
		j = (size_t)match[i];
		if (i > b || j > s)
		{
			code_vcs_merge_change change;

			change.i1 = (long long)b;
			change.chg1 = (long long)(i - b);
			change.i2 = (long long)s;
			change.chg2 = (long long)(j - s);
			script.push_back(change);
		}
		b = i + 1;
		s = j + 1;
	}
	if (b < n || s < m)
	{
		code_vcs_merge_change change;

		change.i1 = (long long)b;
		change.chg1 = (long long)(n - b);
		change.i2 = (long long)s;
		change.chg2 = (long long)(m - s);
		script.push_back(change);
	}
}

//append one merged region, coalescing it into the previous one when the two
//touch in either postimage (git xdl_append_merge); a mode mismatch means conflict
static void code_vcs_merge_append_region(std::vector<code_vcs_merge_region> &regions,
	int mode, long long i0, long long chg0, long long i1, long long chg1,
	long long i2, long long chg2)
{
	code_vcs_merge_region region;

	if (!regions.empty())
	{
		code_vcs_merge_region &last = regions.back();

		if (i1 <= last.i1 + last.chg1 || i2 <= last.i2 + last.chg2)
		{
			if (mode != last.mode) last.mode = 0;
			last.chg0 = i0 + chg0 - last.i0;
			last.chg1 = i1 + chg1 - last.i1;
			last.chg2 = i2 + chg2 - last.i2;
			return;
		}
	}
	region.mode = mode;
	region.i0 = i0;
	region.chg0 = chg0;
	region.i1 = i1;
	region.chg1 = chg1;
	region.i2 = i2;
	region.chg2 = chg2;
	regions.push_back(region);
}

static bool code_vcs_merge_same_lines(const std::vector<std::string> &a, long long ai,
	const std::vector<std::string> &b, long long bi, long long count)
{
	long long k;

	if (ai < 0 || bi < 0 || count < 0 || (size_t)(ai + count) > a.size() ||
		(size_t)(bi + count) > b.size())
	{
		return false;
	}
	for (k = 0; k < count; ++k)
	{
		if (a[(size_t)(ai + k)] != b[(size_t)(bi + k)]) return false;
	}
	return true;
}

//split one conflict region at the lines both sides do share (git xdl_refine_conflicts):
//the surviving sub-regions are the real minimal conflicts, the gaps between them are
//identical lines that are printed once by the next region's prefix copy
static void code_vcs_merge_refine_regions(const std::vector<std::string> &ours,
	const std::vector<std::string> &theirs, std::vector<code_vcs_merge_region> &regions)
{
	std::vector<code_vcs_merge_region> refined;
	size_t i;

	refined.reserve(regions.size());
	for (i = 0; i < regions.size(); ++i)
	{
		const code_vcs_merge_region region = regions[i];
		std::vector<std::string> ours_segment;
		std::vector<std::string> theirs_segment;
		std::vector<code_vcs_merge_change> script;
		size_t k;

		if (region.mode != 0 || region.chg1 == 0 || region.chg2 == 0 ||
			region.i1 < 0 || region.i2 < 0 ||
			(size_t)(region.i1 + region.chg1) > ours.size() ||
			(size_t)(region.i2 + region.chg2) > theirs.size())
		{
			refined.push_back(region);
			continue;
		}
		ours_segment.assign(ours.begin() + (size_t)region.i1,
			ours.begin() + (size_t)(region.i1 + region.chg1));
		theirs_segment.assign(theirs.begin() + (size_t)region.i2,
			theirs.begin() + (size_t)(region.i2 + region.chg2));
		code_vcs_merge_script(ours_segment, theirs_segment, script);
		if (script.empty())
		{
			code_vcs_merge_region clean = region;

			clean.mode = 4;//both sides are identical here: print the lines once
			refined.push_back(clean);
			continue;
		}
		for (k = 0; k < script.size(); ++k)
		{
			code_vcs_merge_region sub;

			sub.mode = 0;
			sub.i0 = region.i0;
			sub.chg0 = region.chg0;
			sub.i1 = region.i1 + script[k].i1;
			sub.chg1 = script[k].chg1;
			sub.i2 = region.i2 + script[k].i2;
			sub.chg2 = script[k].chg2;
			refined.push_back(sub);
		}
	}
	regions.swap(refined);
}

//merge two conflict regions when at most 3 non-conflicting lines separate them
//(git xdl_simplify_non_conflicts at the plain ZEALOUS level used by git merge;
//the ZEALOUS_ALNUM extra rule of merge-file is intentionally not applied)
static void code_vcs_merge_simplify_regions(std::vector<code_vcs_merge_region> &regions)
{
	size_t i = 0;

	while (i + 1 < regions.size())
	{
		code_vcs_merge_region &cur = regions[i];
		code_vcs_merge_region &next = regions[i + 1];
		long long begin = cur.i1 + cur.chg1;
		long long end = next.i1;

		if (cur.mode == 0 && next.mode == 0 &&
			end - begin <= (long long)CODE_VCS_MERGE_SIMPLIFY_GAP)
		{
			cur.chg1 = next.i1 + next.chg1 - cur.i1;
			cur.chg2 = next.i2 + next.chg2 - cur.i2;
			regions.erase(regions.begin() + (long long)(i + 1));
			continue;
		}
		++i;
	}
}

//run the git level merge over three line lists
static void code_vcs_merge_records(const std::vector<std::string> &base,
	const std::vector<std::string> &ours, const std::vector<std::string> &theirs,
	std::vector<code_vcs_merge_region> &regions)
{
	std::vector<code_vcs_merge_change> ours_script;
	std::vector<code_vcs_merge_change> theirs_script;
	long long base_count = (long long)base.size();
	size_t p1 = 0;
	size_t p2 = 0;

	regions.clear();
	code_vcs_merge_script(base, ours, ours_script);
	code_vcs_merge_script(base, theirs, theirs_script);
	while (p1 < ours_script.size() && p2 < theirs_script.size())
	{
		const code_vcs_merge_change &c1 = ours_script[p1];
		const code_vcs_merge_change &c2 = theirs_script[p2];

		if (c1.i1 + c1.chg1 < c2.i1)
		{
			code_vcs_merge_append_region(regions, 1, c1.i1, c1.chg1, c1.i2, c1.chg2,
				c2.i2 - c2.i1 + c1.i1, c1.chg1);
			++p1;
			continue;
		}
		if (c2.i1 + c2.chg1 < c1.i1)
		{
			code_vcs_merge_append_region(regions, 2, c2.i1, c2.chg1,
				c1.i2 - c1.i1 + c2.i1, c2.chg1, c2.i2, c2.chg2);
			++p2;
			continue;
		}
		if (c1.i1 != c2.i1 || c1.chg1 != c2.chg1 || c1.chg2 != c2.chg2 ||
			!code_vcs_merge_same_lines(ours, c1.i2, theirs, c2.i2, c1.chg2))
		{
			long long off = c1.i1 - c2.i1;
			long long ffo = off + c1.chg1 - c2.chg1;
			long long i0 = c1.i1;
			long long i1 = c1.i2;
			long long i2 = c2.i2;
			long long chg0;
			long long chg1;
			long long chg2;

			if (off > 0)
			{
				i0 -= off;
				i1 -= off;
			}
			else
			{
				i2 += off;
			}
			chg0 = c1.i1 + c1.chg1 - i0;
			chg1 = c1.i2 + c1.chg2 - i1;
			chg2 = c2.i2 + c2.chg2 - i2;
			if (ffo < 0)
			{
				chg0 -= ffo;
				chg1 -= ffo;
			}
			else
			{
				chg2 += ffo;
			}
			code_vcs_merge_append_region(regions, 0, i0, chg0, i1, chg1, i2, chg2);
		}
		{
			long long end1 = c1.i1 + c1.chg1;
			long long end2 = c2.i1 + c2.chg1;

			if (end1 >= end2) ++p2;
			if (end2 >= end1) ++p1;
		}
	}
	while (p1 < ours_script.size())
	{
		const code_vcs_merge_change &c = ours_script[p1];

		code_vcs_merge_append_region(regions, 1, c.i1, c.chg1, c.i2, c.chg2,
			c.i1 + (long long)theirs.size() - base_count, c.chg1);
		++p1;
	}
	while (p2 < theirs_script.size())
	{
		const code_vcs_merge_change &c = theirs_script[p2];

		code_vcs_merge_append_region(regions, 2, c.i1, c.chg1,
			c.i1 + (long long)ours.size() - base_count, c.chg1, c.i2, c.chg2);
		++p2;
	}
	code_vcs_merge_refine_regions(ours, theirs, regions);
	code_vcs_merge_simplify_regions(regions);
}

//copy a run of lines, keeping the "no newline at end of file" case when the run
//reaches the end of its file; add_newline emulates git's xdl_recs_copy(add_nl=1).
//Out of range runs are clamped instead of reading past the line list.
static void code_vcs_merge_copy(std::string &out, const std::vector<std::string> &lines,
	bool newline, long long start, long long count, bool add_newline)
{
	long long k;

	if (start < 0 || count <= 0) return;
	if ((size_t)start >= lines.size()) return;
	if ((size_t)(start + count) > lines.size()) count = (long long)lines.size() - start;
	for (k = 0; k < count; ++k)
	{
		out += lines[(size_t)(start + k)];
		if ((size_t)(start + k) + 1 < lines.size() || newline) out += '\n';
	}
	if (add_newline && !out.empty() && out[out.size() - 1] != '\n') out += '\n';
}

//build the whole-file marker fallback (used only when the line engine finds no
//conflict although the P110 file-level decision was conflict, e.g. add/add of an
//empty side, which the P110 engine rejects but git itself would auto-merge)
static int code_vcs_merge_whole_markers(const std::vector<unsigned char> &ours,
	const std::vector<unsigned char> &theirs, const std::string &label,
	std::vector<unsigned char> &out)
{
	code_vcs_text_lines ours_text;
	code_vcs_text_lines theirs_text;
	std::string text;

	out.clear();
	code_vcs_split_text_lines(ours, ours_text);
	code_vcs_split_text_lines(theirs, theirs_text);
	text += "<<<<<<< ours\n";
	code_vcs_merge_copy(text, ours_text.lines, ours_text.newline, 0,
		(long long)ours_text.lines.size(), true);
	text += "=======\n";
	code_vcs_merge_copy(text, theirs_text.lines, theirs_text.newline, 0,
		(long long)theirs_text.lines.size(), true);
	text += ">>>>>>> " + label + "\n";
	if (text.size() > CODE_VCS_MAX_FILE) return -1;
	out.assign(text.begin(), text.end());
	return 0;
}

//render a text conflict the way git merge does: non-conflicting hunks stay merged,
//each conflicting hunk becomes "<<<<<<< ours" / "=======" / ">>>>>>> <label>" with
//LF marker lines (no diff3 "|||||||" base section). 0 markers written, 1 the two
//sides actually merge cleanly, -1 output larger than the object limit.
static int code_vcs_merge_markers(const std::vector<unsigned char> &base,
	const std::vector<unsigned char> &ours, const std::vector<unsigned char> &theirs,
	const std::string &label, std::vector<unsigned char> &out)
{
	code_vcs_text_lines base_text;
	code_vcs_text_lines ours_text;
	code_vcs_text_lines theirs_text;
	std::vector<code_vcs_merge_region> regions;
	std::string text;
	long long pos = 0;
	size_t r;
	bool conflict = false;

	out.clear();
	code_vcs_split_text_lines(base, base_text);
	code_vcs_split_text_lines(ours, ours_text);
	code_vcs_split_text_lines(theirs, theirs_text);
	code_vcs_merge_records(base_text.lines, ours_text.lines, theirs_text.lines, regions);
	for (r = 0; r < regions.size(); ++r)
	{
		const code_vcs_merge_region &region = regions[r];

		if (region.mode == 0)
		{
			conflict = true;
			code_vcs_merge_copy(text, ours_text.lines, ours_text.newline, pos,
				region.i1 - pos, false);
			text += "<<<<<<< ours\n";
			code_vcs_merge_copy(text, ours_text.lines, ours_text.newline, region.i1,
				region.chg1, true);
			text += "=======\n";
			code_vcs_merge_copy(text, theirs_text.lines, theirs_text.newline, region.i2,
				region.chg2, true);
			text += ">>>>>>> " + label + "\n";
			pos = region.i1 + region.chg1;
		}
		else if ((region.mode & 3) != 0)
		{
			code_vcs_merge_copy(text, ours_text.lines, ours_text.newline, pos,
				region.i1 - pos, false);
			if ((region.mode & 1) != 0)
			{
				code_vcs_merge_copy(text, ours_text.lines, ours_text.newline, region.i1,
					region.chg1, (region.mode & 2) != 0);
			}
			if ((region.mode & 2) != 0)
			{
				code_vcs_merge_copy(text, theirs_text.lines, theirs_text.newline,
					region.i2, region.chg2, false);
			}
			pos = region.i1 + region.chg1;
		}
		if (text.size() > CODE_VCS_MAX_FILE) return -1;
	}
	code_vcs_merge_copy(text, ours_text.lines, ours_text.newline, pos,
		(long long)ours_text.lines.size() - pos, false);
	if (text.size() > CODE_VCS_MAX_FILE) return -1;
	out.assign(text.begin(), text.end());
	return conflict ? 0 : 1;
}

//emit one simplified unified diff: '--- a/<path>', '+++ b/<path>', one '@@' hunk header,
//then '-' lines (old side) and '+' lines (new side); common prefix/suffix lines are trimmed,
//changed output is capped per file. Returns 0 emitted, 1 skipped (binary or oversized).
static int code_vcs_emit_diff(const std::string &path,
	const std::vector<unsigned char> &old_data, const std::vector<unsigned char> &new_data,
	unsigned long long &added, unsigned long long &removed, unsigned long long &skipped)
{
	std::vector<std::string> old_lines;
	std::vector<std::string> new_lines;
	size_t prefix = 0;
	size_t suffix = 0;
	size_t old_mid;
	size_t new_mid;
	size_t i;
	long long old_start;
	long long new_start;
	unsigned int emitted_neg = 0;
	unsigned int emitted_pos = 0;

	if (old_data.size() > CODE_VCS_DIFF_MAX || new_data.size() > CODE_VCS_DIFF_MAX ||
		code_vcs_payload_binary(old_data) || code_vcs_payload_binary(new_data))
	{
		++skipped;
		return 1;
	}
	code_vcs_split_lines(old_data, old_lines);
	code_vcs_split_lines(new_data, new_lines);
	while (prefix < old_lines.size() && prefix < new_lines.size() &&
		old_lines[prefix] == new_lines[prefix])
	{
		++prefix;
	}
	while (suffix < old_lines.size() - prefix && suffix < new_lines.size() - prefix &&
		old_lines[old_lines.size() - 1 - suffix] == new_lines[new_lines.size() - 1 - suffix])
	{
		++suffix;
	}
	old_mid = old_lines.size() - prefix - suffix;
	new_mid = new_lines.size() - prefix - suffix;
	if (old_mid == 0 && new_mid == 0) return 0;
	added += new_mid;
	removed += old_mid;
	old_start = (long long)prefix + (old_mid > 0 ? 1 : 0);
	new_start = (long long)prefix + (new_mid > 0 ? 1 : 0);
	printf("--- a/%s\n", path.c_str());
	printf("+++ b/%s\n", path.c_str());
	printf("@@ -%lld,%llu +%lld,%llu @@\n", old_start, (unsigned long long)old_mid,
		new_start, (unsigned long long)new_mid);
	for (i = 0; i < old_mid && emitted_neg < CODE_VCS_DIFF_SIDE_LINES; ++i, ++emitted_neg)
	{
		printf("-%s\n", old_lines[prefix + i].c_str());
	}
	for (i = 0; i < new_mid && emitted_pos < CODE_VCS_DIFF_SIDE_LINES; ++i, ++emitted_pos)
	{
		printf("+%s\n", new_lines[prefix + i].c_str());
	}
	return 0;
}

//path of one merge state file: <repo>/.code/MERGE_HEAD, MERGE_MSG or MERGE_NAME
static std::string code_vcs_merge_state_path(const std::string &repo_dir, const char *file)
{
	return code_vcs_join(repo_dir, file);
}

//path of the P113 merge state file: <repo>/.code/MERGE_HEAD holds the target commit oid
static std::string code_vcs_merge_head_path(const std::string &repo_dir)
{
	return code_vcs_merge_state_path(repo_dir, CODE_VCS_MERGE_HEAD_FILE);
}

static bool code_vcs_merge_in_progress(const std::string &repo_dir)
{
	return code_vcs_file_exists(code_vcs_merge_head_path(repo_dir));
}

//write one merge state file as a single text line through the same locked write as a ref
static int code_vcs_merge_write_file(const std::string &repo_dir, const char *file,
	const std::string &text)
{
	return code_vcs_write_file_locked(code_vcs_merge_state_path(repo_dir, file), text + "\n");
}

static int code_vcs_merge_write_head(const std::string &repo_dir, const std::string &oid)
{
	return code_vcs_merge_write_file(repo_dir, CODE_VCS_MERGE_HEAD_FILE, oid);
}

//drop one merge state file after a finished merge or after --abort; missing is fine
static void code_vcs_merge_clear_file(const std::string &repo_dir, const char *file)
{
	std::string path = code_vcs_merge_state_path(repo_dir, file);

	if (!code_vcs_file_exists(path)) return;
	if (remove(path.c_str()) != 0) code_vcs_warn("can not remove merge state file: " + path);
}

//drop MERGE_HEAD/MERGE_MSG/MERGE_NAME: the merge is finished or aborted
static void code_vcs_merge_clear_state(const std::string &repo_dir)
{
	code_vcs_merge_clear_file(repo_dir, CODE_VCS_MERGE_HEAD_FILE);
	code_vcs_merge_clear_file(repo_dir, CODE_VCS_MERGE_MSG_FILE);
	code_vcs_merge_clear_file(repo_dir, CODE_VCS_MERGE_NAME_FILE);
}

//git two-letter status code of one unmerged index path from its stage bitmask
//(bit 1 = base stage 1, bit 2 = ours stage 2, bit 3 = theirs stage 3): stage 2+3
//is UU (both modified) or AA (both added: no base), stage 2 only is UD (deleted by
//them), stage 3 only is DU (deleted by us); the merge writer never stages a lone
//side without a base, so that case stays a defensive UU
static std::string code_vcs_conflict_code(unsigned int stages)
{
	bool base = (stages & (1u << 1)) != 0;
	bool ours = (stages & (1u << 2)) != 0;
	bool theirs = (stages & (1u << 3)) != 0;

	if (ours && theirs) return base ? std::string("UU") : std::string("AA");
	if (ours) return std::string("UD");
	if (theirs) return std::string("DU");
	return std::string("UU");
}

int Ccode_vcs::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs";
	this->alias = "code_vcs";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->refs.odb = &this->odb;
	this->odb.cwd.clear();
	this->sync_repo();
	return 0;
}

Ccode_vcs::Ccode_vcs()
{
	this->my_init();
}

Ccode_vcs::~Ccode_vcs()
{
}

//publish the repository location to the odb/refs/index components
void Ccode_vcs::sync_repo()
{
	this->odb.repo_dir = this->repo_dir;
	this->refs.repo_dir = this->repo_dir;
	this->index.cwd = this->cwd;
	this->index.repo_root = this->repo_root;
	this->index.repo_dir = this->repo_dir;
}

int Ccode_vcs::run(std::vector<std::string> &args)
{
	int ret;

	this->cwd = code_vcs_get_cwd();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb.cwd = this->cwd;
	this->sync_repo();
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
		else if (cmd == "write-tree") ret = this->cmd_write_tree(args);
		else if (cmd == "add") ret = this->cmd_add(args);
		else if (cmd == "commit") ret = this->cmd_commit(args);
		else if (cmd == "log") ret = this->cmd_log(args);
		else if (cmd == "diff") ret = this->cmd_diff(args);
		else if (cmd == "rev-list") ret = this->cmd_rev_list(args);
		else if (cmd == "branch") ret = this->cmd_branch(args);
		else if (cmd == "tag") ret = this->cmd_tag(args);
		else if (cmd == "checkout") ret = this->cmd_checkout(args);
		else if (cmd == "merge") ret = this->cmd_merge(args);
		else if (cmd == "read-tree") ret = this->cmd_read_tree(args);
		else if (cmd == "ls-files") ret = this->cmd_ls_files(args);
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
	printf("  status --porcelain      three-way HEAD/index/work tree status as XY lines\n");
	printf("                          conflict codes: UU both modified, AA both added, DU deleted by us, UD deleted by them\n");
	printf("  diff [--cached]         simplified line diff: work tree vs index, or index vs HEAD\n");
	printf("  rev-list [--max-count N] walk first-parent commit history from HEAD\n");
	printf("  add <path>...           hash blobs and stage them in .code/index\n");
	printf("  write-tree              build and write tree objects from the index\n");
	printf("  commit -m <msg> [-a]    write-tree + commit object + update refs/heads/master\n");
	printf("  log                     walk the commit history from HEAD\n");
	printf("  branch [<name> [<rev>]] list branches, or create refs/heads/<name> at <rev> (default HEAD)\n");
	printf("  tag [<name> [<rev>]] [-m <msg>]  list tags, or create a lightweight/annotated tag\n");
	printf("  checkout <branch|commit> switch branch or detach HEAD, overwrite the work tree\n");
	printf("  merge <branch|oid> [--ff-only] [--no-ff] [-m <msg>] [--no-markers]  fast-forward or three-way merge\n");
	printf("  merge --abort           restore the HEAD tree into work tree/index and drop the merge state\n");
	printf("  merge --continue        commit a resolved merge: stage-0 index, parents HEAD+MERGE_HEAD, reflog\n");
	printf("  read-tree [--index <path>]  read a git index (v2/v3) or the text .code/index, print the entry count\n");
	printf("  ls-files [--stage]      list index entries as mode oid [stage] path\n");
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
			this->sync_repo();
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
bool Ccode_vcs::find_index_repo()
{
	std::string dir = this->cwd;
	int depth = 0;

	this->repo_root.clear();
	this->repo_dir.clear();
	if (dir.empty()) return false;
	while (depth++ < CODE_VCS_MAX_DEPTH)
	{
		std::string parent;

		if (code_vcs_dir_exists(code_vcs_join(dir, ".git")) ||
			code_vcs_dir_exists(code_vcs_join(dir, ".code")))
		{
			this->repo_root = dir;
			this->repo_dir = code_vcs_join(dir, ".code");
			this->sync_repo();
			return true;
		}
		parent = code_vcs_parent(dir);
		if (parent.empty() || parent == dir) break;
		dir = parent;
	}
	return false;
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
	this->sync_repo();
	printf("vcs_init=ok repo=%s\n", root.c_str());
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
	ret = this->odb.read_file(file, payload, CODE_VCS_MAX_FILE);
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
	if (this->odb.build_blob(payload, blob) != 0 || this->odb.hash_blob(blob, sha) != 0) return 1;
	if (write_object)
	{
		if (!this->find_repo())
		{
			code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
			return 1;
		}
		if (this->odb.store_object(sha, blob) != 0) return 1;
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
	std::string rev;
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
		else if (rev.empty()) rev = args[i];
		else
		{
			code_vcs_error("usage: cat-file -t|-p <sha>");
			return 1;
		}
	}
	if (!mode || rev.empty())
	{
		code_vcs_error("usage: cat-file -t|-p <sha>");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (code_vcs_is_sha(rev))
	{
		sha = code_vcs_lower(rev);
	}
	else if (this->refs.resolve_rev(rev, sha) != 0)
	{
		code_vcs_error("unknown revision: " + rev);
		return 1;
	}
	if (this->odb.read_object(sha, blob) != 0) return 1;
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
	if (this->refs.resolve_rev(rev, sha) != 0)
	{
		code_vcs_error("unknown revision: " + rev);
		return 1;
	}
	printf("vcs_rev=%s\n", sha.c_str());
	return 0;
}

//read .code/index into a flat path -> blob map. The native L1 text index is parsed
//line by line; after a P113 conflict the file is a binary DIRC v2 whose stage 1/2/3
//entries carry no work-tree state, so only stage 0 entries enter the flat map and the
//other commands keep working (a conflicted path simply looks absent from the index).
int Ccode_vcs::load_index(std::map<std::string, std::string> &index)
{
	std::string path = code_vcs_join(this->repo_dir, "index");
	std::vector<unsigned char> data;
	std::string text;
	size_t pos = 0;
	unsigned int line_no = 0;

	index.clear();
	if (!code_vcs_file_exists(path)) return 0;//missing index means empty index
	if (this->odb.read_file(path, data, CODE_VCS_MAX_FILE) != 0)
	{
		code_vcs_error("can not read index: " + path);
		return 1;
	}
	if (data.size() >= 4 && data[0] == 'D' && data[1] == 'I' && data[2] == 'R' &&
		data[3] == 'C')
	{
		std::vector<code_vcs_index_entry> entries;
		size_t k;

		if (this->index.read_binary_index(data, entries) != 0) return 1;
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

int Ccode_vcs::save_index(const std::map<std::string, std::string> &index)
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

int Ccode_vcs::rel_from_root(const std::string &path, std::string &rel)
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

int Ccode_vcs::add_file(const std::string &full, const std::string &rel,
	std::map<std::string, std::string> &changes)
{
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
	ret = this->odb.read_file(full, payload, CODE_VCS_MAX_FILE);
	if (ret == 1)
	{
		code_vcs_error("file too large (max 64 MiB): " + rel);
		return 1;
	}
	if (ret != 0)
	{
		code_vcs_error("can not read file: " + rel);
		return 1;
	}
	if (this->odb.build_object("blob", payload, blob) != 0 || this->odb.hash_blob(blob, sha) != 0) return 1;
	if (this->odb.store_object(sha, blob) != 0) return 1;
	changes[rel] = sha;
	return 0;
}

int Ccode_vcs::walk_add(const std::string &dir, const std::string &rel, int depth,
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
			if (this->walk_add(full, child_rel, depth + 1, changes) != 0) return 1;
		}
		else if (this->add_file(full, child_rel, changes) != 0) return 1;
	}
	return 0;
}

int Ccode_vcs::add_path(const std::string &arg, std::map<std::string, std::string> &changes)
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
	else full = code_vcs_normalize(code_vcs_join(this->cwd, arg));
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
	if (this->rel_from_root(full, rel) != 0)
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
		std::string check = this->repo_root;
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
	if (is_dir) return this->walk_add(full, rel, 0, changes);
	ret = this->add_file(full, rel, changes);
	return ret;
}

int Ccode_vcs::cmd_add(std::vector<std::string> &args)
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> changes;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> targets;
	size_t i;

	if (args.size() < 2)
	{
		code_vcs_error("usage: add <path>...");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	for (i = 1; i < args.size(); ++i)
	{
		std::string full;

		if (args[i].empty())
		{
			code_vcs_error("path not found: " + args[i]);
			return 1;
		}
		full = code_vcs_is_abs(args[i]) ? code_vcs_normalize(args[i]) :
			code_vcs_normalize(code_vcs_join(this->cwd, args[i]));
		if (!code_vcs_file_exists(full) && !code_vcs_dir_exists(full))
		{
			code_vcs_error("path not found: " + args[i]);
			return 1;
		}
		targets.push_back(args[i]);
	}
	if (this->load_index(index) != 0) return 1;
	for (i = 0; i < targets.size(); ++i)
	{
		if (this->add_path(targets[i], changes) != 0) return 1;
	}
	if (!changes.empty())
	{
		std::map<std::string, unsigned int> stages;

		for (it = changes.begin(); it != changes.end(); ++it) index[it->first] = it->second;
		if (this->merge_index_stages(stages) != 0) return 1;
		if (stages.empty())
		{
			if (this->save_index(index) != 0) return 1;
		}
		else
		{
			//P114: resolving one path of a multi-path conflict must not drop the stages of
			//the other paths; keep every entry of another path and write stage 0 for the
			//added paths, so merge --continue still refuses until all conflicts are resolved
			std::string index_path = code_vcs_join(this->repo_dir, "index");
			std::vector<code_vcs_index_entry> entries;
			std::vector<code_vcs_index_entry> saved;
			std::string source;
			bool keep_stage = false;
			size_t k;

			if (this->index.read_index(index_path, entries, source) != 0) return 1;
			for (k = 0; k < entries.size(); ++k)
			{
				if (changes.find(entries[k].path) != changes.end()) continue;
				saved.push_back(entries[k]);
			}
			for (it = changes.begin(); it != changes.end(); ++it)
			{
				code_vcs_index_entry entry;

				entry.path = it->first;
				entry.oid = it->second;
				entry.mode = 0100644u;
				entry.stage = 0;
				saved.push_back(entry);
			}
			for (k = 0; k < saved.size(); ++k)
			{
				if (saved[k].stage != 0) keep_stage = true;
			}
			if (keep_stage)
			{
				if (this->index.save_binary_index(index_path, saved) != 0) return 1;
			}
			else if (this->save_index(index) != 0) return 1;//last conflict resolved: L1 text again
		}
	}
	for (it = changes.begin(); it != changes.end(); ++it)
	{
		printf("vcs_add_line %s %s\n", it->second.c_str(), it->first.c_str());
	}
	printf("vcs_add=ok added=%u\n", (unsigned int)changes.size());
	return 0;
}

//flat path -> blob map (index or a merged tree) into the nested in-memory tree
int Ccode_vcs::build_files_tree(const std::map<std::string, std::string> &files,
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

int Ccode_vcs::build_index_tree(code_vcs_tree_node &root, size_t &files)
{
	std::map<std::string, std::string> index;

	files = 0;
	if (this->load_index(index) != 0) return 1;
	return this->build_files_tree(index, root, files);
}

int Ccode_vcs::write_tree_node(code_vcs_tree_node &node, size_t &trees, std::string &oid)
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
	if (this->odb.write_object("tree", payload, oid) != 0) return 1;
	++trees;
	return 0;
}

int Ccode_vcs::write_index_tree(std::string &oid, size_t &files)
{
	code_vcs_tree_node root;
	size_t trees = 0;

	files = 0;
	if (this->build_index_tree(root, files) != 0) return 1;
	return this->write_tree_node(root, trees, oid);
}

//write the tree objects of an arbitrary flat file map (used by merge, which never
//touches .code/index before the merge is known to be clean)
int Ccode_vcs::write_files_tree(const std::map<std::string, std::string> &files,
	std::string &oid, size_t &count)
{
	code_vcs_tree_node root;
	size_t trees = 0;

	oid.clear();
	count = 0;
	if (this->build_files_tree(files, root, count) != 0) return 1;
	return this->write_tree_node(root, trees, oid);
}

int Ccode_vcs::cmd_write_tree(std::vector<std::string> &args)
{
	std::string oid;
	size_t files = 0;

	if (args.size() != 1)
	{
		code_vcs_error("usage: write-tree");		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->write_index_tree(oid, files) != 0) return 1;
	printf("vcs_write_tree=ok tree=%s entries=%llu\n", oid.c_str(),
		(unsigned long long)files);
	return 0;
}

int Ccode_vcs::read_ident(const std::string &author_arg, const std::string &date_arg,
	code_vcs_ident &ident)
{
	const char *env;

	ident.name = "iwant";
	ident.email = "iwant@localhost";
	ident.date = 1700000000;
	ident.tz = "+0800";
	env = getenv("VCS_AUTHOR_NAME");
	if (env && env[0]) ident.name = env;
	env = getenv("VCS_AUTHOR_EMAIL");
	if (env && env[0]) ident.email = env;
	env = getenv("VCS_AUTHOR_DATE");
	if (env && env[0])
	{
		if (!code_vcs_parse_date_text(env, ident.date, ident.tz))
		{
			code_vcs_error("invalid VCS_AUTHOR_DATE: " + std::string(env));
			return 1;
		}
	}
	if (!author_arg.empty())
	{
		std::string name;
		std::string email;

		if (!code_vcs_parse_author_arg(author_arg, name, email))
		{
			code_vcs_error("invalid --author: " + author_arg);
			return 1;
		}
		ident.name = name;
		if (!email.empty()) ident.email = email;
	}
	if (!date_arg.empty())
	{
		if (!code_vcs_parse_date_text(date_arg, ident.date, ident.tz))
		{
			code_vcs_error("invalid --date: " + date_arg);
			return 1;
		}
	}
	if (!code_vcs_is_valid_ident_text(ident.name) || !code_vcs_is_valid_ident_text(ident.email) ||
		ident.email.find(' ') != std::string::npos)
	{
		code_vcs_error("invalid commit identity");
		return 1;
	}
	return 0;
}

int Ccode_vcs::cmd_commit(std::vector<std::string> &args)
{
	std::string message;
	std::string author_arg;
	std::string date_arg;
	std::string head_ref;
	std::string old_sha;
	std::string tree_oid;
	std::string commit_oid;
	std::vector<std::string> parents;
	code_vcs_ident ident;
	std::vector<unsigned char> payload;
	size_t files = 0;
	bool have_message = false;
	bool stage_all = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-m" || a == "--message")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			message = args[++i];
			have_message = true;
		}
		else if (a == "-a" || a == "--all")
		{
			stage_all = true;
		}
		else if (a == "--author")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			author_arg = args[++i];
		}
		else if (a == "--date")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_COMMIT_USAGE);
				return 1;
			}
			date_arg = args[++i];
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else
		{
			code_vcs_error(CODE_VCS_COMMIT_USAGE);
			return 1;
		}
	}
	if (!have_message)
	{
		code_vcs_error(CODE_VCS_COMMIT_USAGE);
		return 1;
	}
	if (message.size() > CODE_VCS_MAX_MESSAGE)
	{
		code_vcs_error("commit message too long (max 1 MiB)");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->refs.read_head(head_ref, old_sha) < 0) return 1;
	if (stage_all)
	{
		std::map<std::string, std::string> index;
		std::map<std::string, std::string> changes;
		std::map<std::string, std::string>::const_iterator it;

		if (this->load_index(index) != 0) return 1;
		if (this->walk_add(this->repo_root, "", 0, changes) != 0) return 1;
		if (!changes.empty())
		{
			for (it = changes.begin(); it != changes.end(); ++it) index[it->first] = it->second;
			if (this->save_index(index) != 0) return 1;
		}
	}
	if (this->read_ident(author_arg, date_arg, ident) != 0) return 1;
	code_vcs_strip_trailing_newlines(message);
	if (this->write_index_tree(tree_oid, files) != 0) return 1;
	if (!old_sha.empty())
	{
		std::string parent_type;
		std::vector<unsigned char> parent_payload;

		if (this->odb.read_object_any(old_sha, parent_type, parent_payload) != 0) return 1;
		if (parent_type != "commit")
		{
			code_vcs_error("HEAD is not a commit: " + old_sha);
			return 1;
		}
		parents.push_back(old_sha);
	}
	if (this->odb.build_commit_payload(tree_oid, parents, ident, message, payload) != 0) return 1;
	if (this->odb.write_object("commit", payload, commit_oid) != 0) return 1;
	{
		std::string ident_line = code_vcs_ident_text(ident);
		std::string ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;

		if (this->refs.update_ref_atomic(ref_name, commit_oid, old_sha, ident_line, message) != 0)
		{
			return 1;
		}
	}
	printf("vcs_commit=ok sha=%s tree=%s parent=%s\n", commit_oid.c_str(),
		tree_oid.c_str(), parents.empty() ? "none" : parents[0].c_str());
	return 0;
}

int Ccode_vcs::cmd_log(std::vector<std::string> &args)
{
	std::string sha;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;
	std::map<std::string, char> seen;
	unsigned int commits = 0;

	if (args.size() != 1)
	{
		code_vcs_error("usage: log");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->refs.resolve_rev("HEAD", sha) != 0)
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	while (!sha.empty())
	{
		if (seen.find(sha) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + sha);
			return 1;
		}
		seen[sha] = 1;
		if (this->odb.read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + sha);
			return 1;
		}
		if (this->odb.parse_commit(sha, payload, commit) != 0) return 1;
		printf("vcs_log sha=%s tree=%s parents=%u author=%s <%s> date=%lld subject=%s\n",
			commit.oid.c_str(), commit.tree.c_str(),
			(unsigned int)commit.parents.size(), commit.author_name.c_str(),
			commit.author_email.c_str(), commit.author_date, commit.subject.c_str());
		++commits;
		if (commit.parents.empty()) break;
		sha = commit.parents[0];//linear history: only the first parent is walked
	}
	printf("vcs_log=ok commits=%u\n", commits);
	return 0;
}

//hash every work tree file (never .code, never symlinks): rel path -> blob sha;
//a file whose content can not be hashed stays present with an empty sha
int Ccode_vcs::walk_worktree(const std::string &dir, const std::string &rel, int depth,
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
		ret = this->odb.hash_file_blob(full, sha);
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

//read the merge stages of .code/index: path -> bitmask 1<<stage (bit 1 base stage 1,
//bit 2 ours stage 2, bit 3 theirs stage 3); a missing index or one with only stage-0
//entries yields an empty map, i.e. there is no merge conflict to report
int Ccode_vcs::merge_index_stages(std::map<std::string, unsigned int> &stages)
{
	std::string path = code_vcs_join(this->repo_dir, "index");
	std::vector<code_vcs_index_entry> entries;
	std::string source;
	size_t i;

	stages.clear();
	if (!code_vcs_file_exists(path)) return 0;
	if (this->index.read_index(path, entries, source) != 0) return 1;
	for (i = 0; i < entries.size(); ++i)
	{
		if (entries[i].stage == 0) continue;
		stages[entries[i].path] |= 1u << entries[i].stage;
	}
	return 0;
}

//three-way status (HEAD commit tree vs .code/index vs work tree); output is one
//'vcs_status_line <XY> <path>' line per changed path, '_' marks an empty column:
//X = index vs HEAD: 'A' added, 'M' modified, 'D' deleted, '_' same;
//Y = work tree vs index: 'M' modified, 'D' deleted, '_' same;
//"??" untracked; deleted files keep the other column empty ("D_", "_D");
//an unmerged path (index stage 1/2/3) prints the git conflict code UU (both
//modified), AA (both added), DU (deleted by us) or UD (deleted by them) instead of
//the two columns and is counted only in the summary's conflicts=<n> field, which is
//appended only when n > 0 so a conflict-free summary stays byte-identical
int Ccode_vcs::status_porcelain()
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	std::map<std::string, unsigned int> stages;
	std::map<std::string, std::string> conflict_codes;
	std::map<std::string, std::string>::const_iterator it;
	std::map<std::string, std::string>::const_iterator cit;
	std::map<std::string, unsigned int>::const_iterator sit;
	std::vector<std::string> paths;
	unsigned int staged = 0;
	unsigned int unstaged = 0;
	unsigned int untracked = 0;
	unsigned int conflicts = 0;
	size_t i;

	if (this->load_index(index) != 0) return 1;
	if (this->merge_index_stages(stages) != 0) return 1;
	if (this->refs.head_tree_files(head) != 0) return 1;
	if (this->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
	for (sit = stages.begin(); sit != stages.end(); ++sit)
	{
		conflict_codes[sit->first] = code_vcs_conflict_code(sit->second);
	}
	for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
	for (it = head.begin(); it != head.end(); ++it) paths.push_back(it->first);
	for (it = worktree.begin(); it != worktree.end(); ++it) paths.push_back(it->first);
	for (cit = conflict_codes.begin(); cit != conflict_codes.end(); ++cit)
	{
		paths.push_back(cit->first);//an unmerged path may be in none of the three sides
	}
	std::sort(paths.begin(), paths.end());
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	for (i = 0; i < paths.size(); ++i)
	{
		const std::string &path = paths[i];
		std::map<std::string, std::string>::const_iterator ci = conflict_codes.find(path);
		std::map<std::string, std::string>::const_iterator hi;
		std::map<std::string, std::string>::const_iterator ii;
		std::map<std::string, std::string>::const_iterator wi;
		bool in_head;
		bool in_index;
		bool in_work;
		char x = '_';
		char y = '_';

		if (ci != conflict_codes.end())
		{
			printf("vcs_status_line %s %s\n", ci->second.c_str(), path.c_str());
			++conflicts;
			continue;
		}
		hi = head.find(path);
		ii = index.find(path);
		wi = worktree.find(path);
		in_head = hi != head.end();
		in_index = ii != index.end();
		in_work = wi != worktree.end();
		if (!in_head && !in_index)
		{
			printf("vcs_status_line ?? %s\n", path.c_str());
			++untracked;
			continue;
		}
		if (!in_head && in_index) x = 'A';
		else if (in_head && !in_index) x = 'D';
		else if (code_vcs_lower(hi->second) != code_vcs_lower(ii->second)) x = 'M';
		if (in_index)
		{
			if (!in_work) y = 'D';
			else if (!wi->second.empty() && code_vcs_lower(wi->second) != code_vcs_lower(ii->second)) y = 'M';
		}
		if (x == 'A' || x == 'M' || x == 'D') ++staged;
		if (y == 'M' || y == 'D') ++unstaged;
		if (x == '_' && y == '_') continue;//tracked and unchanged: nothing to report
		printf("vcs_status_line %c%c %s\n", x, y, path.c_str());
	}
	if (conflicts > 0)
	{
		printf("vcs_status=ok staged=%u unstaged=%u untracked=%u conflicts=%u\n",
			staged, unstaged, untracked, conflicts);
	}
	else
	{
		printf("vcs_status=ok staged=%u unstaged=%u untracked=%u\n", staged, unstaged, untracked);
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
				int ret = this->odb.hash_file_blob(full, sha);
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
	int porcelain = 0;
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> hits;
	std::map<std::string, std::string>::const_iterator it;
	int untracked = 0;
	int modified = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--short" || args[i] == "-s") short_mode = 1;
		else if (args[i] == "--porcelain") porcelain = 1;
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
	if (porcelain) return this->status_porcelain();//new three-way XY mode
	if (this->load_index(index) != 0) return 1;
	if (this->walk_status(this->repo_root, "", 0, index, hits, untracked, modified) != 0) return 1;
	if (!short_mode) printf("vcs_status=ok untracked=%d modified=%d\n", untracked, modified);
	for (it = hits.begin(); it != hits.end(); ++it)
	{
		printf("vcs_status_line %s %s\n", it->second.c_str(), it->first.c_str());
	}
	return 0;
}

//line diff: default compares work tree vs index, --cached compares index vs HEAD;
//output per changed text file: '--- a/<path>', '+++ b/<path>', '@@ ... @@', '-'/'+' lines;
//binary or oversized sides are skipped and counted; no changes => files=0 exit 0
int Ccode_vcs::cmd_diff(std::vector<std::string> &args)
{
	int cached = 0;
	size_t i;
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	const std::map<std::string, std::string> *old_map = nullptr;
	const std::map<std::string, std::string> *new_map = nullptr;
	std::map<std::string, std::string>::const_iterator it;
	std::vector<std::string> paths;
	std::string head_ref;
	std::string head_sha;
	unsigned long long added = 0;
	unsigned long long removed = 0;
	unsigned long long skipped = 0;
	unsigned int files = 0;

	for (i = 1; i < args.size(); ++i)
	{
		if (args[i] == "--cached") cached = 1;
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
	if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
	if (!cached && head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (cached)
	{
		if (this->refs.head_tree_files(head) != 0) return 1;
		old_map = &head;
		new_map = &index;
		for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
		for (it = head.begin(); it != head.end(); ++it) paths.push_back(it->first);
	}
	else
	{
		if (this->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
		old_map = &index;
		new_map = &worktree;
		for (it = index.begin(); it != index.end(); ++it) paths.push_back(it->first);
	}
	std::sort(paths.begin(), paths.end());
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	for (i = 0; i < paths.size(); ++i)
	{
		const std::string &path = paths[i];
		std::map<std::string, std::string>::const_iterator oi = old_map->find(path);
		std::map<std::string, std::string>::const_iterator ni = new_map->find(path);
		bool in_old = oi != old_map->end();
		bool in_new = ni != new_map->end();
		std::vector<unsigned char> old_payload;
		std::vector<unsigned char> new_payload;

		if (in_old && in_new &&
			code_vcs_lower(oi->second) == code_vcs_lower(ni->second)) continue;
		if (!cached && in_new && ni->second.empty())
		{
			code_vcs_warn("file content unknown, skipped: " + path);
			++skipped;
			continue;
		}
		if (in_old)
		{
			if (this->odb.read_blob_payload(code_vcs_lower(oi->second), old_payload) != 0) return 1;
		}
		if (in_new)
		{
			if (cached)
			{
				if (this->odb.read_blob_payload(code_vcs_lower(ni->second), new_payload) != 0) return 1;
			}
			else
			{
				int ret = this->odb.read_file(code_vcs_native_path(this->repo_root, path),
					new_payload, CODE_VCS_DIFF_MAX);

				if (ret == 1)
				{
					++skipped;
					continue;
				}
				if (ret != 0)
				{
					code_vcs_error("can not read file: " + path);
					return 1;
				}
			}
		}
		if (code_vcs_emit_diff(path, old_payload, new_payload, added, removed, skipped) == 0)
		{
			++files;
		}
	}
	printf("vcs_diff=ok files=%u added=%llu removed=%llu skipped=%llu\n", files, added, removed, skipped);
	return 0;
}

//first-parent history from HEAD: one 'vcs_rev_list_line <oid>' per commit; --max-count N caps it
int Ccode_vcs::cmd_rev_list(std::vector<std::string> &args)
{
	long long max_count = -1;
	size_t i;
	std::string sha;
	std::string type;
	std::vector<unsigned char> payload;
	code_vcs_commit commit;
	std::map<std::string, char> seen;
	unsigned long long commits = 0;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--max-count")
		{
			std::string value;

			if (i + 1 >= args.size())
			{
				code_vcs_error("usage: rev-list [--max-count N]");
				return 1;
			}
			value = args[++i];
			if (!code_vcs_parse_count(value, max_count))
			{
				code_vcs_error("invalid --max-count: " + value);
				return 1;
			}
		}
		else if (a.size() >= 12 && a.compare(0, 12, "--max-count=") == 0)
		{
			std::string value = a.substr(12);

			if (!code_vcs_parse_count(value, max_count))
			{
				code_vcs_error("invalid --max-count: " + value);
				return 1;
			}
		}
		else if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		else
		{
			code_vcs_error("usage: rev-list [--max-count N]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->refs.resolve_rev("HEAD", sha) != 0)
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	while (!sha.empty() && (max_count < 0 || commits < (unsigned long long)max_count))
	{
		if (seen.find(sha) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + sha);
			return 1;
		}
		seen[sha] = 1;
		if (this->odb.read_object_any(sha, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + sha);
			return 1;
		}
		if (this->odb.parse_commit(sha, payload, commit) != 0) return 1;
		printf("vcs_rev_list_line %s\n", sha.c_str());
		++commits;
		if (commit.parents.empty()) break;
		sha = commit.parents[0];//first parent only, same as log
	}
	printf("vcs_rev_list=ok commits=%llu\n", commits);
	return 0;
}

//vcs branch [<name> [<rev>]]: no name lists refs/heads (current branch gets a " *" suffix);
//a name creates refs/heads/<name> at <rev> (default HEAD) through ref lock file + rename
int Ccode_vcs::cmd_branch(std::vector<std::string> &args)
{
	std::string name;
	std::string rev;
	std::string ref_name;
	std::string oid;
	std::string head_ref;
	std::string head_sha;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (!a.empty() && a[0] == '-')
		{
			code_vcs_error("unknown option: " + a);
			return 1;
		}
		if (name.empty()) name = a;
		else if (rev.empty()) rev = a;
		else
		{
			code_vcs_error("usage: branch [<name> [<rev>]]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (name.empty())
	{
		std::map<std::string, std::string> refs;
		std::map<std::string, std::string>::const_iterator it;
		unsigned int branches = 0;

		if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
		if (this->refs.list_refs("refs/heads", refs) != 0) return 1;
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
	if (this->refs.resolve_commit(rev, oid) != 0) return 1;
	ref_name = "refs/heads/" + name;
	if (this->refs.ref_exists(ref_name))
	{
		code_vcs_error("branch already exists: " + name);
		return 1;
	}
	if (this->refs.create_ref_locked(ref_name, oid) != 0) return 1;
	printf("vcs_branch=ok name=%s sha=%s\n", name.c_str(), oid.c_str());
	return 0;
}

//vcs tag [<name> [<rev>]] [-m <msg>]: no name lists refs/tags (annotated tags are peeled);
//-m writes a git-format "tag" object, otherwise the ref points at the commit directly
int Ccode_vcs::cmd_tag(std::vector<std::string> &args)
{
	std::string name;
	std::string rev;
	std::string message;
	std::string ref_name;
	std::string oid;
	bool have_message = false;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "-m" || a == "--message")
		{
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
		else if (rev.empty()) rev = a;
		else
		{
			code_vcs_error("usage: tag [<name> [<rev>]] [-m <message>]");
			return 1;
		}
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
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
		if (this->refs.list_refs("refs/tags", refs) != 0) return 1;
		for (it = refs.begin(); it != refs.end(); ++it)
		{
			std::string short_name = it->first.substr(strlen("refs/tags/"));
			std::string peeled;

			if (this->refs.peel_tag(it->second, peeled) != 0)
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
	if (this->refs.resolve_commit(rev, oid) != 0) return 1;
	ref_name = "refs/tags/" + name;
	if (this->refs.ref_exists(ref_name))
	{
		code_vcs_error("tag already exists: " + name);
		return 1;
	}
	if (!have_message)
	{
		if (this->refs.create_ref_locked(ref_name, oid) != 0) return 1;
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
		if (this->read_ident("", "", ident) != 0) return 1;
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
		if (this->odb.write_object("tag", payload, tag_oid) != 0) return 1;
		if (this->refs.create_ref_locked(ref_name, tag_oid) != 0) return 1;
		printf("vcs_tag=ok name=%s sha=%s object=%s\n", name.c_str(), tag_oid.c_str(), oid.c_str());
	}
	return 0;
}

//a checkout must never lose local work: staged changes (HEAD tree vs index), unstaged changes
//(index vs work tree) and untracked files that the target tree would overwrite are all dirty
int Ccode_vcs::checkout_dirty(const std::map<std::string, std::string> &target_files, bool &dirty)
{
	std::map<std::string, std::string> index;
	std::map<std::string, std::string> head;
	std::map<std::string, std::string> worktree;
	std::map<std::string, std::string>::const_iterator it;

	dirty = false;
	if (this->load_index(index) != 0) return 1;
	if (this->refs.head_tree_files(head) != 0) return 1;
	if (this->walk_worktree(this->repo_root, "", 0, worktree) != 0) return 1;
	for (it = index.begin(); it != index.end(); ++it)
	{
		std::map<std::string, std::string>::const_iterator hi;

		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		hi = head.find(it->first);
		if (hi == head.end() || code_vcs_lower(hi->second) != code_vcs_lower(it->second)) dirty = true;
	}
	for (it = head.begin(); it != head.end(); ++it)
	{
		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		if (index.find(it->first) == index.end()) dirty = true;
	}
	for (it = index.begin(); it != index.end(); ++it)
	{
		std::map<std::string, std::string>::const_iterator wi;

		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		wi = worktree.find(it->first);
		if (wi == worktree.end()) dirty = true;
		else if (wi->second.empty() || code_vcs_lower(wi->second) != code_vcs_lower(it->second)) dirty = true;
	}
	for (it = worktree.begin(); it != worktree.end(); ++it)
	{
		if (index.find(it->first) != index.end()) continue;
		if (head.find(it->first) != head.end()) continue;
		if (target_files.find(it->first) != target_files.end()) dirty = true;
	}
	return 0;
}

//write one work-tree file from a blob payload: same-directory temporary + atomic rename
int Ccode_vcs::write_worktree_file(const std::string &full, const std::vector<unsigned char> &payload)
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
//afterwards so a failed materialization leaves the old ref in place
int Ccode_vcs::materialize_files(const std::map<std::string, std::string> &old_files,
	const std::map<std::string, std::string> &target_files)
{
	std::map<std::string, std::string>::const_iterator it;

	for (it = target_files.begin(); it != target_files.end(); ++it)
	{
		std::vector<unsigned char> blob;
		std::string full = code_vcs_native_path(this->repo_root, it->first);

		if (this->odb.read_blob_payload(it->second, blob) != 0) return 1;
		if (this->write_worktree_file(full, blob) != 0) return 1;
	}
	for (it = old_files.begin(); it != old_files.end(); ++it)
	{
		std::string full;

		if (target_files.find(it->first) != target_files.end()) continue;
		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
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
//rewrite .code/index from that tree and switch HEAD atomically; local changes are refused
int Ccode_vcs::cmd_checkout(std::vector<std::string> &args)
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
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (this->refs.resolve_checkout_target(target, oid, branch, detached) != 0) return 1;
	if (this->odb.read_object_any(oid, type, payload) != 0) return 1;
	if (type != "commit")
	{
		code_vcs_error("not a commit: " + oid);
		return 1;
	}
	if (this->odb.parse_commit(oid, payload, commit) != 0) return 1;
	if (this->odb.flatten_tree(commit.tree, "", target_files, 0) != 0) return 1;
	if (code_vcs_filter_tree_files(target_files) != 0) return 1;
	if (this->checkout_dirty(target_files, dirty) != 0) return 1;
	if (dirty)
	{
		code_vcs_error("local changes would be overwritten");
		return 1;
	}
	if (this->refs.head_tree_files(old_files) != 0) return 1;
	if (this->materialize_files(old_files, target_files) != 0) return 1;
	if (detached)
	{
		if (this->refs.write_head_atomic(oid + "\n") != 0) return 1;
	}
	else
	{
		if (this->refs.write_head_atomic("ref: refs/heads/" + branch + "\n") != 0) return 1;
	}
	printf("vcs_checkout=ok target=%s mode=%s files=%llu\n", target.c_str(),
		detached ? "detached" : "branch", (unsigned long long)target_files.size());
	return 0;
}

//collect every commit reachable from commit_oid (BFS over all parents, self included)
int Ccode_vcs::collect_ancestors(const std::string &commit_oid,
	std::map<std::string, char> &ancestors)
{
	std::vector<std::string> queue;
	size_t head = 0;

	ancestors.clear();
	if (!code_vcs_is_sha(commit_oid))
	{
		code_vcs_error("invalid commit object name: " + commit_oid);
		return 1;
	}
	ancestors[commit_oid] = 1;
	queue.push_back(commit_oid);
	while (head < queue.size())
	{
		std::string current = queue[head++];
		std::string type;
		std::vector<unsigned char> payload;
		code_vcs_commit commit;
		size_t i;

		if (queue.size() > CODE_VCS_MERGE_MAX_WALK)
		{
			code_vcs_error("commit history too large to merge");
			return 1;
		}
		if (this->odb.read_object_any(current, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + current);
			return 1;
		}
		if (this->odb.parse_commit(current, payload, commit) != 0) return 1;
		for (i = 0; i < commit.parents.size(); ++i)
		{
			if (ancestors.find(commit.parents[i]) != ancestors.end()) continue;
			ancestors[commit.parents[i]] = 1;
			queue.push_back(commit.parents[i]);
		}
	}
	return 0;
}

//nearest common ancestor along the first-parent chain of ours: the first chain commit
//that is reachable from theirs. A chain walk yields one base, so the multiple-base case
//of criss-cross merges is not resolved here; unrelated histories return an empty base.
int Ccode_vcs::find_merge_base(const std::string &ours,
	const std::map<std::string, char> &theirs_ancestors, std::string &base)
{
	std::string current = ours;
	std::map<std::string, char> seen;
	int depth = 0;

	base.clear();
	while (!current.empty())
	{
		std::string type;
		std::vector<unsigned char> payload;
		code_vcs_commit commit;

		if (seen.find(current) != seen.end())
		{
			code_vcs_error("commit cycle detected at: " + current);
			return 1;
		}
		seen[current] = 1;
		if (theirs_ancestors.find(current) != theirs_ancestors.end())
		{
			base = current;
			return 0;
		}
		if (++depth > CODE_VCS_MERGE_MAX_WALK)
		{
			code_vcs_error("commit history too large to merge");
			return 1;
		}
		if (this->odb.read_object_any(current, type, payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("not a commit object: " + current);
			return 1;
		}
		if (this->odb.parse_commit(current, payload, commit) != 0) return 1;
		if (commit.parents.empty()) break;
		current = commit.parents[0];
	}
	return 0;//empty base: the two histories are unrelated
}

//resolve one path of the three-way merge: file-level fast paths first, then a line merge
//of the three blob payloads; conflict is set (and no new blob written) when both sides
//changed the path differently. Returns 0 resolved/conflict, 1 fatal error.
int Ccode_vcs::merge_file_content(const std::string &base_oid, bool base_present,
	const std::string &ours_oid, bool ours_present,
	const std::string &theirs_oid, bool theirs_present,
	std::string &result_oid, bool &result_present, bool &conflict)
{
	std::string base = code_vcs_lower(base_oid);
	std::string ours = code_vcs_lower(ours_oid);
	std::string theirs = code_vcs_lower(theirs_oid);

	result_oid.clear();
	result_present = false;
	conflict = false;
	if (!base_present)
	{
		//added on one or both sides; equal content is a clean add of that content
		if (!ours_present)
		{
			result_present = theirs_present;
			result_oid = theirs;
			return 0;
		}
		if (!theirs_present)
		{
			result_present = true;
			result_oid = ours;
			return 0;
		}
		if (ours == theirs)
		{
			result_present = true;
			result_oid = ours;
			return 0;
		}
		conflict = true;//both added with different content: no base to merge against
		return 0;
	}
	if (!ours_present && !theirs_present) return 0;//both deleted the path
	if (!ours_present)
	{
		if (base == theirs) return 0;//only ours deleted: keep the deletion
		conflict = true;//delete/modify conflict
		return 0;
	}
	if (!theirs_present)
	{
		if (base == ours) return 0;//only theirs deleted: keep the deletion
		conflict = true;//delete/modify conflict
		return 0;
	}
	if (ours == theirs)
	{
		result_present = true;
		result_oid = ours;
		return 0;
	}
	if (base == ours)
	{
		result_present = true;
		result_oid = theirs;
		return 0;
	}
	if (base == theirs)
	{
		result_present = true;
		result_oid = ours;
		return 0;
	}
	{
		std::vector<unsigned char> base_payload;
		std::vector<unsigned char> ours_payload;
		std::vector<unsigned char> theirs_payload;
		std::vector<unsigned char> merged;
		int ret;

		if (this->odb.read_blob_payload(base, base_payload) != 0) return 1;
		if (this->odb.read_blob_payload(ours, ours_payload) != 0) return 1;
		if (this->odb.read_blob_payload(theirs, theirs_payload) != 0) return 1;
		ret = code_vcs_merge3(base_payload, ours_payload, theirs_payload, merged);
		if (ret < 0)
		{
			code_vcs_error("merged file too large (max 64 MiB)");
			return 1;
		}
		if (ret == 1)
		{
			conflict = true;
			return 0;
		}
		if (this->odb.write_object("blob", merged, result_oid) != 0) return 1;
		result_present = true;
		return 0;
	}
}

//three-way merge of two flattened commit trees against their base; result_files holds
//the clean resolution and conflicts the paths either side changed differently
int Ccode_vcs::merge_files(const std::map<std::string, std::string> &base_files,
	const std::map<std::string, std::string> &ours_files,
	const std::map<std::string, std::string> &theirs_files,
	std::map<std::string, std::string> &result_files,
	std::vector<std::string> &conflicts)
{
	std::map<std::string, char> paths;
	std::map<std::string, char>::const_iterator pit;
	std::map<std::string, std::string>::const_iterator it;

	result_files.clear();
	conflicts.clear();
	for (it = base_files.begin(); it != base_files.end(); ++it) paths[it->first] = 1;
	for (it = ours_files.begin(); it != ours_files.end(); ++it) paths[it->first] = 1;
	for (it = theirs_files.begin(); it != theirs_files.end(); ++it) paths[it->first] = 1;
	for (pit = paths.begin(); pit != paths.end(); ++pit)
	{
		const std::string &path = pit->first;
		std::map<std::string, std::string>::const_iterator bit = base_files.find(path);
		std::map<std::string, std::string>::const_iterator oit = ours_files.find(path);
		std::map<std::string, std::string>::const_iterator tit = theirs_files.find(path);
		std::string result_oid;
		bool result_present = false;
		bool conflict = false;

		if (this->merge_file_content(
			bit == base_files.end() ? std::string() : bit->second, bit != base_files.end(),
			oit == ours_files.end() ? std::string() : oit->second, oit != ours_files.end(),
			tit == theirs_files.end() ? std::string() : tit->second, tit != theirs_files.end(),
			result_oid, result_present, conflict) != 0)
		{
			return 1;
		}
		if (conflict)
		{
			conflicts.push_back(path);
			continue;
		}
		if (result_present) result_files[path] = result_oid;
	}
	return 0;
}

//P113 default-mode conflict state: write the git style marker version of every
//conflicted text file into the work tree (binary and delete/modify conflicts keep
//the surviving side), stage 1/2/3 entries into a binary DIRC v2 .code/index (stage 0
//for the cleanly merged paths), record the target commit in MERGE_HEAD and the merge
//message/target name in MERGE_MSG/MERGE_NAME (P114) so that "merge --abort" can
//restore the pre-merge state and "merge --continue" can finish the merge. No ref is
//moved and no commit is written; returns 1 like the conflict itself (summary here).
int Ccode_vcs::merge_conflict_state(
	const std::map<std::string, std::string> &base_files,
	const std::map<std::string, std::string> &ours_files,
	const std::map<std::string, std::string> &theirs_files,
	const std::map<std::string, std::string> &clean_files,
	const std::vector<std::string> &conflicts,
	const std::string &target_oid, const std::string &target,
	const std::string &message)
{
	std::map<std::string, std::string> clean = clean_files;
	std::map<std::string, std::vector<unsigned char> > writes;
	std::vector<code_vcs_index_entry> entries;
	std::map<std::string, std::string>::const_iterator it;
	std::map<std::string, std::vector<unsigned char> >::const_iterator wit;
	size_t i;

	if (code_vcs_filter_tree_files(clean) != 0) return 1;//never write .code internals
	for (it = clean.begin(); it != clean.end(); ++it)
	{
		std::vector<unsigned char> payload;
		code_vcs_index_entry entry;

		if (this->odb.read_blob_payload(code_vcs_lower(it->second), payload) != 0) return 1;
		writes[it->first] = payload;
		entry.path = it->first;
		entry.oid = code_vcs_lower(it->second);
		entry.mode = 0100644u;
		entry.stage = 0;
		entries.push_back(entry);
	}
	for (i = 0; i < conflicts.size(); ++i)
	{
		const std::string &path = conflicts[i];
		std::map<std::string, std::string>::const_iterator bit = base_files.find(path);
		std::map<std::string, std::string>::const_iterator oit = ours_files.find(path);
		std::map<std::string, std::string>::const_iterator tit = theirs_files.find(path);
		bool base_present = bit != base_files.end();
		bool ours_present = oit != ours_files.end();
		bool theirs_present = tit != theirs_files.end();
		std::vector<unsigned char> payload;

		if (code_vcs_is_checkout_skipped_path(path))
		{
			code_vcs_error("invalid merge path: " + path);
			return 1;
		}
		if (!ours_present && !theirs_present) continue;//unreachable: both deleted is clean
		if (ours_present && theirs_present)
		{
			std::vector<unsigned char> base_payload;
			std::vector<unsigned char> ours_payload;
			std::vector<unsigned char> theirs_payload;
			bool binary;

			if (base_present && this->odb.read_blob_payload(code_vcs_lower(bit->second),
				base_payload) != 0)
			{
				return 1;
			}
			if (this->odb.read_blob_payload(code_vcs_lower(oit->second), ours_payload) != 0) return 1;
			if (this->odb.read_blob_payload(code_vcs_lower(tit->second), theirs_payload) != 0)
			{
				return 1;
			}
			binary = code_vcs_payload_binary(base_payload) ||
				code_vcs_payload_binary(ours_payload) ||
				code_vcs_payload_binary(theirs_payload);
			if (binary)
			{
				payload = ours_payload;//git leaves ours in the work tree for binary conflicts
			}
			else
			{
				int ret = code_vcs_merge_markers(base_payload, ours_payload, theirs_payload,
					target, payload);

				if (ret < 0)
				{
					code_vcs_error("conflict marker file too large: " + path);
					return 1;
				}
				if (ret == 1 &&
					code_vcs_merge_whole_markers(ours_payload, theirs_payload, target, payload) != 0)
				{
					code_vcs_error("conflict marker file too large: " + path);
					return 1;
				}
			}
		}
		else if (ours_present)
		{
			if (this->odb.read_blob_payload(code_vcs_lower(oit->second), payload) != 0) return 1;
		}
		else
		{
			if (this->odb.read_blob_payload(code_vcs_lower(tit->second), payload) != 0) return 1;
		}
		writes[path] = payload;
		//stage 1 base / 2 ours / 3 theirs; executable bit is not modelled (always 100644)
		if (base_present)
		{
			code_vcs_index_entry entry;

			entry.path = path;
			entry.oid = code_vcs_lower(bit->second);
			entry.mode = 0100644u;
			entry.stage = 1;
			entries.push_back(entry);
		}
		if (ours_present)
		{
			code_vcs_index_entry entry;

			entry.path = path;
			entry.oid = code_vcs_lower(oit->second);
			entry.mode = 0100644u;
			entry.stage = 2;
			entries.push_back(entry);
		}
		if (theirs_present)
		{
			code_vcs_index_entry entry;

			entry.path = path;
			entry.oid = code_vcs_lower(tit->second);
			entry.mode = 0100644u;
			entry.stage = 3;
			entries.push_back(entry);
		}
	}
	//work tree: merged and marker files first, then the cleanly deleted tracked files
	for (wit = writes.begin(); wit != writes.end(); ++wit)
	{
		std::string full = code_vcs_native_path(this->repo_root, wit->first);

		if (this->write_worktree_file(full, wit->second) != 0) return 1;
	}
	for (it = ours_files.begin(); it != ours_files.end(); ++it)
	{
		std::string full;

		if (writes.find(it->first) != writes.end()) continue;
		if (code_vcs_is_checkout_skipped_path(it->first)) continue;
		full = code_vcs_native_path(this->repo_root, it->first);
		if (!code_vcs_file_exists(full)) continue;
		if (remove(full.c_str()) != 0)
		{
			code_vcs_error("can not remove work tree file: " + it->first);
			return 1;
		}
	}
	//conflict index stages, then the merge state files; the summary comes last
	if (this->index.save_binary_index(code_vcs_join(this->repo_dir, "index"), entries) != 0) return 1;
	if (code_vcs_merge_write_head(this->repo_dir, target_oid) != 0) return 1;
	if (code_vcs_merge_write_file(this->repo_dir, CODE_VCS_MERGE_MSG_FILE, message) != 0) return 1;
	if (code_vcs_merge_write_file(this->repo_dir, CODE_VCS_MERGE_NAME_FILE, target) != 0) return 1;
	for (i = 0; i < conflicts.size(); ++i)
	{
		printf("vcs_merge_conflict %s\n", conflicts[i].c_str());
	}
	printf("vcs_merge=failed conflicts=%u\n", (unsigned int)conflicts.size());
	return 1;
}

//vcs merge --abort: put the HEAD tree (the ours commit) back into the work tree and
//write the L1 text index again, then drop MERGE_HEAD/MERGE_MSG/MERGE_NAME. The conflict
//state is intentionally discarded without a dirty check (that is what aborting means).
int Ccode_vcs::merge_abort()
{
	std::string head_ref;
	std::string head_sha;
	std::string index_path = code_vcs_join(this->repo_dir, "index");
	std::map<std::string, std::string> head_files;
	std::map<std::string, std::string> old_files;
	size_t i;

	if (!code_vcs_merge_in_progress(this->repo_dir))
	{
		code_vcs_error("no merge in progress");
		return 1;
	}
	if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
	if (head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (this->refs.head_tree_files(head_files) != 0) return 1;
	if (code_vcs_filter_tree_files(head_files) != 0) return 1;
	if (code_vcs_file_exists(index_path))
	{
		std::vector<code_vcs_index_entry> entries;
		std::string source;

		if (this->index.read_index(index_path, entries, source) != 0) return 1;
		for (i = 0; i < entries.size(); ++i)
		{
			old_files[entries[i].path] = code_vcs_lower(entries[i].oid);
		}
	}
	if (this->materialize_files(old_files, head_files) != 0) return 1;
	code_vcs_merge_clear_state(this->repo_dir);
	printf("vcs_merge_abort=ok, files=%u\n", (unsigned int)head_files.size());
	return 0;
}

//vcs merge --continue: finish a conflicted merge. A merge must be in progress
//(.code/MERGE_HEAD exists) and .code/index must have no unmerged stage 1/2/3 entries;
//the stage-0 index becomes the tree through the write-tree kernel, the commit gets
//parents HEAD (ours) then MERGE_HEAD (theirs) and the message from .code/MERGE_MSG
//(fallback: the P110 default message built from .code/MERGE_NAME, then
//"Merge <short oid>"). The commit object is written first; only a successful atomic
//branch/HEAD + reflog update removes the three merge state files, so a failed ref
//write leaves MERGE_HEAD in place and the merge resumable.
int Ccode_vcs::merge_continue()
{
	std::string head_ref;
	std::string head_sha;
	std::string merge_sha;
	std::string merge_text;
	std::string message;
	std::string target_name;
	std::string merge_msg_path = code_vcs_merge_state_path(this->repo_dir, CODE_VCS_MERGE_MSG_FILE);
	std::string merge_name_path = code_vcs_merge_state_path(this->repo_dir, CODE_VCS_MERGE_NAME_FILE);
	std::string tree_oid;
	std::string commit_oid;
	std::string ident_line;
	std::string ref_name;
	std::map<std::string, unsigned int> stages;
	std::vector<std::string> parents;
	std::vector<unsigned char> payload;
	code_vcs_ident ident;
	bool have_message = false;
	size_t files = 0;

	if (!code_vcs_merge_in_progress(this->repo_dir))
	{
		code_vcs_error("no merge in progress");
		return 1;
	}
	if (this->merge_index_stages(stages) != 0) return 1;
	if (!stages.empty())
	{
		code_vcs_error("unmerged index entries remain");
		return 1;
	}
	if (this->odb.read_text(code_vcs_merge_head_path(this->repo_dir), merge_text,
		CODE_VCS_MAX_REF) != 0)
	{
		code_vcs_error("can not read merge state: " + code_vcs_merge_head_path(this->repo_dir));
		return 1;
	}
	code_vcs_trim(merge_text);
	if (!code_vcs_is_sha(merge_text))
	{
		code_vcs_error("invalid MERGE_HEAD: " + merge_text);
		return 1;
	}
	merge_sha = code_vcs_lower(merge_text);
	{
		std::string type;
		std::vector<unsigned char> merge_payload;

		if (this->odb.read_object_any(merge_sha, type, merge_payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("MERGE_HEAD is not a commit: " + merge_sha);
			return 1;
		}
	}
	if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
	if (head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	//message priority: MERGE_MSG content > P110 default from MERGE_NAME > short oid
	if (code_vcs_file_exists(merge_msg_path))
	{
		if (this->odb.read_text(merge_msg_path, message, CODE_VCS_MAX_MESSAGE) != 0)
		{
			code_vcs_error("can not read merge message: " + merge_msg_path);
			return 1;
		}
		have_message = true;
	}
	else if (code_vcs_file_exists(merge_name_path) &&
		this->odb.read_text(merge_name_path, target_name, CODE_VCS_MAX_REF) == 0)
	{
		code_vcs_trim(target_name);
		if (!target_name.empty())
		{
			message = code_vcs_merge_message(target_name, merge_sha);
			have_message = true;
		}
	}
	if (!have_message) message = "Merge " + merge_sha.substr(0, CODE_VCS_MERGE_SHORT_OID);
	code_vcs_strip_trailing_newlines(message);
	if (this->read_ident("", "", ident) != 0) return 1;
	ident_line = code_vcs_ident_text(ident);
	if (this->write_index_tree(tree_oid, files) != 0) return 1;
	parents.push_back(head_sha);
	parents.push_back(merge_sha);
	if (this->odb.build_commit_payload(tree_oid, parents, ident, message, payload) != 0) return 1;
	if (this->odb.write_object("commit", payload, commit_oid) != 0) return 1;
	ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;
	if (this->refs.update_ref_atomic(ref_name, commit_oid, head_sha, ident_line, message) != 0)
	{
		return 1;//the merge state stays: a failed ref write must stay resumable
	}
	code_vcs_merge_clear_state(this->repo_dir);
	printf("vcs_merge_continue=ok commit=%s parents=2 files=%llu\n", commit_oid.c_str(),
		(unsigned long long)files);
	return 0;
}

//vcs merge <branch|oid> [--ff-only] [--no-ff] [-m <message>] [--no-markers]:
//up-to-date when the target is already reachable from HEAD; fast-forward moves the
//current branch (or detached HEAD) over the target tree through the checkout kernel
//without a commit; otherwise a three-way merge against the merge base writes a
//two-parent commit (parents ours, theirs), materializes the work tree/index and moves
//the ref. Default mode on a conflict writes conflict markers into the work tree, stage
//1/2/3 entries into .code/index and the target oid/message/name into
//MERGE_HEAD/MERGE_MSG/MERGE_NAME, then exits 1; --no-markers keeps the P110 whole
//refusal (nothing written but the conflict lines); --abort restores the HEAD tree and
//drops the merge state; --continue commits the resolved index with two parents.
int Ccode_vcs::cmd_merge(std::vector<std::string> &args)
{
	std::string target;
	std::string message;
	std::string target_oid;
	std::string head_ref;
	std::string head_sha;
	std::string base_oid;
	std::string commit_oid;
	std::string tree_oid;
	std::string ident_line;
	std::string ref_name;
	std::map<std::string, std::string> base_files;
	std::map<std::string, std::string> ours_files;
	std::map<std::string, std::string> theirs_files;
	std::map<std::string, std::string> result_files;
	std::map<std::string, std::string> old_files;
	std::map<std::string, char> ours_ancestors;
	std::map<std::string, char> theirs_ancestors;
	std::vector<std::string> conflicts;
	std::vector<std::string> parents;
	std::vector<unsigned char> payload;
	code_vcs_ident ident;
	bool have_message = false;
	bool ff_only = false;
	bool no_ff = false;
	bool no_markers = false;
	bool abort_mode = false;
	bool continue_mode = false;
	bool target_is_ancestor;
	bool head_is_ancestor;
	bool fast_forward;
	bool dirty = false;
	size_t files = 0;
	size_t i;

	for (i = 1; i < args.size(); ++i)
	{
		const std::string &a = args[i];

		if (a == "--ff-only") ff_only = true;
		else if (a == "--no-ff") no_ff = true;
		else if (a == "--no-markers") no_markers = true;
		else if (a == "--abort") abort_mode = true;
		else if (a == "--continue") continue_mode = true;
		else if (a == "-m" || a == "--message")
		{
			if (i + 1 >= args.size())
			{
				code_vcs_error(CODE_VCS_MERGE_USAGE);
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
		else if (target.empty()) target = a;
		else
		{
			code_vcs_error(CODE_VCS_MERGE_USAGE);
			return 1;
		}
	}
	if (abort_mode || continue_mode)
	{
		if (abort_mode && continue_mode)
		{
			code_vcs_error("options --abort and --continue are mutually exclusive");
			return 1;
		}
		if (!target.empty() || no_markers || ff_only || no_ff || have_message)
		{
			code_vcs_error(CODE_VCS_MERGE_USAGE);
			return 1;
		}
	}
	else if (target.empty())
	{
		code_vcs_error(CODE_VCS_MERGE_USAGE);
		return 1;
	}
	if (ff_only && no_ff)
	{
		code_vcs_error("options --ff-only and --no-ff are mutually exclusive");
		return 1;
	}
	if (message.size() > CODE_VCS_MAX_MESSAGE)
	{
		code_vcs_error("merge message too long (max 1 MiB)");
		return 1;
	}
	if (!this->find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + this->cwd + ")");
		return 1;
	}
	if (abort_mode) return this->merge_abort();
	if (continue_mode) return this->merge_continue();
	if (this->refs.read_head(head_ref, head_sha) < 0) return 1;
	if (head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (this->refs.resolve_commit(target, target_oid) != 0) return 1;
	if (this->collect_ancestors(head_sha, ours_ancestors) != 0) return 1;
	if (this->collect_ancestors(target_oid, theirs_ancestors) != 0) return 1;
	target_is_ancestor = ours_ancestors.find(target_oid) != ours_ancestors.end();
	head_is_ancestor = theirs_ancestors.find(head_sha) != theirs_ancestors.end();
	if (target_oid == head_sha || target_is_ancestor)
	{
		printf("vcs_merge=ok type=up-to-date\n");//no operation: already merged into HEAD
		return 0;
	}
	if (ff_only && !head_is_ancestor)
	{
		code_vcs_error("not possible to fast-forward");
		return 1;
	}
	if (this->odb.read_commit_files(head_sha, ours_files) != 0) return 1;
	if (this->odb.read_commit_files(target_oid, theirs_files) != 0) return 1;
	fast_forward = head_is_ancestor && !no_ff;
	if (fast_forward)
	{
		result_files = theirs_files;
	}
	else
	{
		if (this->find_merge_base(head_sha, theirs_ancestors, base_oid) != 0) return 1;
		if (base_oid.empty())
		{
			code_vcs_error("refusing to merge unrelated histories");
			return 1;
		}
		if (this->odb.read_commit_files(base_oid, base_files) != 0) return 1;
		if (this->merge_files(base_files, ours_files, theirs_files, result_files, conflicts) != 0)
		{
			return 1;
		}
		if (!conflicts.empty())
		{
			if (no_markers)
			{
				for (i = 0; i < conflicts.size(); ++i)
				{
					printf("vcs_merge_conflict %s\n", conflicts[i].c_str());
				}
				printf("vcs_merge=failed conflicts=%u\n", (unsigned int)conflicts.size());
				return 1;
			}
			{
				std::string state_message = have_message ? message :
					code_vcs_merge_message(target, target_oid);

				code_vcs_strip_trailing_newlines(state_message);
				return this->merge_conflict_state(base_files, ours_files, theirs_files,
					result_files, conflicts, target_oid, target, state_message);
			}
		}
	}
	if (code_vcs_filter_tree_files(result_files) != 0) return 1;
	if (this->checkout_dirty(result_files, dirty) != 0) return 1;
	if (dirty)
	{
		code_vcs_error("local changes would be overwritten");
		return 1;
	}
	if (this->read_ident("", "", ident) != 0) return 1;
	ident_line = code_vcs_ident_text(ident);
	if (!fast_forward)
	{
		if (this->write_files_tree(result_files, tree_oid, files) != 0) return 1;
		if (!have_message) message = code_vcs_merge_message(target, target_oid);
		code_vcs_strip_trailing_newlines(message);
		parents.push_back(head_sha);
		parents.push_back(target_oid);
		if (this->odb.build_commit_payload(tree_oid, parents, ident, message, payload) != 0) return 1;
		if (this->odb.write_object("commit", payload, commit_oid) != 0) return 1;
	}
	old_files = ours_files;
	if (this->materialize_files(old_files, result_files) != 0) return 1;
	ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;
	if (this->refs.update_ref_atomic(ref_name, fast_forward ? target_oid : commit_oid, head_sha,
		ident_line, fast_forward ? ("merge " + target + ": Fast-forward") : message) != 0)
	{
		return 1;
	}
	code_vcs_merge_clear_state(this->repo_dir);//a finished merge never leaves merge state behind
	if (fast_forward)
	{
		printf("vcs_merge=ok type=fast-forward from=%s to=%s files=%u\n",
			head_sha.c_str(), target_oid.c_str(), (unsigned int)result_files.size());
	}
	else
	{
		printf("vcs_merge=ok type=merge from=%s to=%s commit=%s files=%u\n",
			head_sha.c_str(), target_oid.c_str(), commit_oid.c_str(),
			(unsigned int)result_files.size());
	}
	return 0;
}

//vcs read-tree [--index <path>]: read a git index (DIRC v2/v3, sha1 or sha256
//object names) or the native text L1 .code/index and report the entry count;
//default file is <repo_root>/.git/index, falling back to <repo_root>/.code/index
int Ccode_vcs::cmd_read_tree(std::vector<std::string> &args)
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
		if (!this->find_index_repo())
		{
			code_vcs_error("not a repository (no .git or .code directory from " + this->cwd + ")");
			return 1;
		}
		index_path = this->index.default_index_path();
		if (index_path.empty())
		{
			code_vcs_error("invalid index: no index file (.git/index or .code/index)");
			return 1;
		}
	}
	else
	{
		if (!code_vcs_is_abs(index_path)) index_path = code_vcs_join(this->cwd, index_path);
		index_path = code_vcs_normalize(index_path);
	}
	if (this->index.read_index(index_path, entries, source) != 0) return 1;
	printf("vcs_read_tree=ok entries=%u source=%s\n",
		(unsigned int)entries.size(), source.c_str());
	return 0;
}

//vcs ls-files [--stage]: list the entries of the default index
//(.git/index first, then .code/index); --stage adds the merge stage column
int Ccode_vcs::cmd_ls_files(std::vector<std::string> &args)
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
	if (!this->find_index_repo())
	{
		code_vcs_error("not a repository (no .git or .code directory from " + this->cwd + ")");
		return 1;
	}
	index_path = this->index.default_index_path();
	if (index_path.empty())
	{
		code_vcs_error("invalid index: no index file (.git/index or .code/index)");
		return 1;
	}
	if (this->index.read_index(index_path, entries, source) != 0) return 1;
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
