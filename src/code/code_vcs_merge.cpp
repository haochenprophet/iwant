#include "code_vcs_merge.h"
#include "code_vcs.h"

#include <stdio.h>
#include <stdlib.h>

//Ccode_vcs_merge (P116): the three-way merge engine of the vcs package, split out of
//Ccode_vcs so the command object keeps the dispatch only. The worker owns:
//  - the P110 clean/conflict line merge (LCS with the oversized-file prefix/suffix
//    fallback) that decides whether three blob payloads have a clean result;
//  - the P113 conflict marker engine, a port of git xdiff's xdl_do_merge: the two way
//    "merge" style keeps the XDL_MERGE_ZEALOUS level of P113 (conflict refinement and
//    the 3-line hunk simplification, byte for byte); the P116 "diff3" style drops the
//    level to XDL_MERGE_EAGER exactly like git does for XDL_MERGE_DIFF3 (the base
//    preimage is being shown, so refining/simplifying is skipped) and inserts the
//    "||||||| base" section between the ours block and the ======= divider;
//  - the P113/P114 conflict state: marker files into the work tree, stage 1/2/3
//    entries into a binary DIRC v2 .code/index, MERGE_HEAD/MERGE_MSG/MERGE_NAME;
//  - merge --abort (HEAD tree back into work tree/index) and merge --continue (the
//    resolved stage-0 index becomes a two parent commit and the ref/reflog moves);
//  - the merge sub command cmd_merge, called by Ccode_vcs::cmd_merge.
//The marker style is selected by VCS_MERGE_CONFLICT_STYLE (unset/"merge" = P113,
//"diff3" = P116); an unknown value is refused so a typo never silently changes the
//conflict format. Object bytes stay in Ccode_vcs_odb, the work tree/index/tree in
//Ccode_vcs_tree/Ccode_vcs_index, refs in Ccode_vcs_refs and commits in Ccode_vcs_commit.

namespace n_code_vcs {

Ccode_vcs_merge::Ccode_vcs_merge()
{
	this->my_init();
}

Ccode_vcs_merge::~Ccode_vcs_merge()
{
}

int Ccode_vcs_merge::my_init(void *p)
{
	(void)p;
	this->name = "Ccode_vcs_merge";
	this->alias = "code_vcs_merge";
	this->cwd.clear();
	this->repo_root.clear();
	this->repo_dir.clear();
	this->odb = nullptr;
	this->refs = nullptr;
	this->index = nullptr;
	this->tree = nullptr;
	this->commit = nullptr;
	return 0;
}

//marker style of a conflicted merge: unset or "merge" keeps the P113 two way markers,
//"diff3" selects the P116 git diff3 layout. An unknown value fails the merge instead of
//falling back silently, so a typo in the env var is visible.
int code_vcs_merge_conflict_style(int &style)
{
	const char *env = getenv(CODE_VCS_MERGE_STYLE_ENV);
	std::string value = env ? env : "";

	if (value.empty() || value == "merge")
	{
		style = CODE_VCS_MERGE_STYLE_MERGE;
		return 0;
	}
	if (value == "diff3")
	{
		style = CODE_VCS_MERGE_STYLE_DIFF3;
		return 0;
	}
	code_vcs_error("invalid " + std::string(CODE_VCS_MERGE_STYLE_ENV) + ": " + value +
		" (must be diff3 or merge)");
	return 1;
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
// P113 conflict markers: a port of git xdiff's three-way merge (xdl_do_merge).
// The P113 "merge" style runs at XDL_MERGE_ZEALOUS, the level `git merge` uses: it
// marks the overlapping changes as conflicts, then refines every conflict by diffing
// the two sides and merges two conflicts separated by at most 3 non-conflicting
// lines into one marker block. The P116 "diff3" style runs at XDL_MERGE_EAGER, which
// is what git forces for XDL_MERGE_DIFF3: the same overlapping-change conflicts are
// reported without refinement or simplification, and each conflict prints its base
// preimage as well. Only the stdio-free line lists are kept here.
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
	long long i0;//base preimage range (the diff3 "||||||| base" section, P116)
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

//run the git level merge over three line lists; refine selects the XDL_MERGE_ZEALOUS
//post-processing (P113 "merge" style). The P116 diff3 style passes refine = false,
//which is exactly git's XDL_MERGE_EAGER level for XDL_MERGE_DIFF3: the regions built
//by the script walk are reported as they are.
static void code_vcs_merge_records(const std::vector<std::string> &base,
	const std::vector<std::string> &ours, const std::vector<std::string> &theirs,
	std::vector<code_vcs_merge_region> &regions, bool refine)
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
	if (refine)
	{
		code_vcs_merge_refine_regions(ours, theirs, regions);
		code_vcs_merge_simplify_regions(regions);
	}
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
//empty side, which the P110 engine rejects but git itself would auto-merge). In the
//diff3 style the whole base file becomes the "||||||| base" section, so the fallback
//keeps one marker shape for every conflict.
static int code_vcs_merge_whole_markers(const std::vector<unsigned char> &base,
	const std::vector<unsigned char> &ours, const std::vector<unsigned char> &theirs,
	const std::string &label, bool diff3, std::vector<unsigned char> &out)
{
	code_vcs_text_lines base_text;
	code_vcs_text_lines ours_text;
	code_vcs_text_lines theirs_text;
	std::string text;

	out.clear();
	code_vcs_split_text_lines(base, base_text);
	code_vcs_split_text_lines(ours, ours_text);
	code_vcs_split_text_lines(theirs, theirs_text);
	text += "<<<<<<< ours\n";
	code_vcs_merge_copy(text, ours_text.lines, ours_text.newline, 0,
		(long long)ours_text.lines.size(), true);
	if (diff3)
	{
		text += "||||||| base\n";
		code_vcs_merge_copy(text, base_text.lines, base_text.newline, 0,
			(long long)base_text.lines.size(), true);
	}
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
//LF marker lines; diff3 inserts "||||||| base" plus the base preimage between the
//ours block and the ======= divider (P116). 0 markers written, 1 the two sides
//actually merge cleanly, -1 output larger than the object limit.
static int code_vcs_merge_markers(const std::vector<unsigned char> &base,
	const std::vector<unsigned char> &ours, const std::vector<unsigned char> &theirs,
	const std::string &label, bool diff3, std::vector<unsigned char> &out)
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
	code_vcs_merge_records(base_text.lines, ours_text.lines, theirs_text.lines, regions, !diff3);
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
			if (diff3)
			{
				text += "||||||| base\n";
				code_vcs_merge_copy(text, base_text.lines, base_text.newline, region.i0,
					region.chg0, true);
			}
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

//path of one merge state file: <repo>/.code/MERGE_HEAD, MERGE_MSG or MERGE_NAME
static std::string code_vcs_merge_state_path(const std::string &repo_dir, const char *file)
{
	return code_vcs_join(repo_dir, file);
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
std::string code_vcs_conflict_code(unsigned int stages)
{
	bool base = (stages & (1u << 1)) != 0;
	bool ours = (stages & (1u << 2)) != 0;
	bool theirs = (stages & (1u << 3)) != 0;

	if (ours && theirs) return base ? std::string("UU") : std::string("AA");
	if (ours) return std::string("UD");
	if (theirs) return std::string("DU");
	return std::string("UU");
}

//resolve one path of the three-way merge: file-level fast paths first, then a line merge
//of the three blob payloads; conflict is set (and no new blob written) when both sides
//changed the path differently. Returns 0 resolved/conflict, 1 fatal error.
int Ccode_vcs_merge::merge_file_content(const std::string &base_oid, bool base_present,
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

		if (this->odb->read_blob_payload(base, base_payload) != 0) return 1;
		if (this->odb->read_blob_payload(ours, ours_payload) != 0) return 1;
		if (this->odb->read_blob_payload(theirs, theirs_payload) != 0) return 1;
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
		if (this->odb->write_object("blob", merged, result_oid) != 0) return 1;
		result_present = true;
		return 0;
	}
}

//three-way merge of two flattened commit trees against their base; result_files holds
//the clean resolution and conflicts the paths either side changed differently
int Ccode_vcs_merge::merge_files(const std::map<std::string, std::string> &base_files,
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
//style selects the P113 two way or the P116 diff3 marker layout.
int Ccode_vcs_merge::merge_conflict_state(
	const std::map<std::string, std::string> &base_files,
	const std::map<std::string, std::string> &ours_files,
	const std::map<std::string, std::string> &theirs_files,
	const std::map<std::string, std::string> &clean_files,
	const std::vector<std::string> &conflicts,
	const std::string &target_oid, const std::string &target,
	const std::string &message, int style)
{
	std::map<std::string, std::string> clean = clean_files;
	std::map<std::string, std::vector<unsigned char> > writes;
	std::vector<code_vcs_index_entry> entries;
	std::map<std::string, std::string>::const_iterator it;
	std::map<std::string, std::vector<unsigned char> >::const_iterator wit;
	bool diff3 = style == CODE_VCS_MERGE_STYLE_DIFF3;
	size_t i;

	if (code_vcs_filter_tree_files(clean) != 0) return 1;//never write .code internals
	for (it = clean.begin(); it != clean.end(); ++it)
	{
		std::vector<unsigned char> payload;
		code_vcs_index_entry entry;

		if (this->odb->read_blob_payload(code_vcs_lower(it->second), payload) != 0) return 1;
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

			if (base_present && this->odb->read_blob_payload(code_vcs_lower(bit->second),
				base_payload) != 0)
			{
				return 1;
			}
			if (this->odb->read_blob_payload(code_vcs_lower(oit->second), ours_payload) != 0) return 1;
			if (this->odb->read_blob_payload(code_vcs_lower(tit->second), theirs_payload) != 0)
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
					target, diff3, payload);

				if (ret < 0)
				{
					code_vcs_error("conflict marker file too large: " + path);
					return 1;
				}
				if (ret == 1 &&
					code_vcs_merge_whole_markers(base_payload, ours_payload, theirs_payload,
						target, diff3, payload) != 0)
				{
					code_vcs_error("conflict marker file too large: " + path);
					return 1;
				}
			}
		}
		else if (ours_present)
		{
			if (this->odb->read_blob_payload(code_vcs_lower(oit->second), payload) != 0) return 1;
		}
		else
		{
			if (this->odb->read_blob_payload(code_vcs_lower(tit->second), payload) != 0) return 1;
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

		if (this->tree->write_worktree_file(full, wit->second) != 0) return 1;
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
	if (this->index->save_binary_index(code_vcs_join(this->repo_dir, "index"), entries) != 0) return 1;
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
int Ccode_vcs_merge::merge_abort()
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
	if (this->refs->read_head(head_ref, head_sha) < 0) return 1;
	if (head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (this->refs->head_tree_files(head_files) != 0) return 1;
	if (code_vcs_filter_tree_files(head_files) != 0) return 1;
	if (code_vcs_file_exists(index_path))
	{
		std::vector<code_vcs_index_entry> entries;
		std::string source;

		if (this->index->read_index(index_path, entries, source) != 0) return 1;
		for (i = 0; i < entries.size(); ++i)
		{
			old_files[entries[i].path] = code_vcs_lower(entries[i].oid);
		}
	}
	if (this->tree->materialize_files(old_files, head_files) != 0) return 1;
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
int Ccode_vcs_merge::merge_continue(Ccode_vcs &vcs)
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
	if (vcs.merge_index_stages(stages) != 0) return 1;
	if (!stages.empty())
	{
		code_vcs_error("unmerged index entries remain");
		return 1;
	}
	if (this->odb->read_text(code_vcs_merge_head_path(this->repo_dir), merge_text,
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

		if (this->odb->read_object_any(merge_sha, type, merge_payload) != 0) return 1;
		if (type != "commit")
		{
			code_vcs_error("MERGE_HEAD is not a commit: " + merge_sha);
			return 1;
		}
	}
	if (this->refs->read_head(head_ref, head_sha) < 0) return 1;
	if (head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	//message priority: MERGE_MSG content > P110 default from MERGE_NAME > short oid
	if (code_vcs_file_exists(merge_msg_path))
	{
		if (this->odb->read_text(merge_msg_path, message, CODE_VCS_MAX_MESSAGE) != 0)
		{
			code_vcs_error("can not read merge message: " + merge_msg_path);
			return 1;
		}
		have_message = true;
	}
	else if (code_vcs_file_exists(merge_name_path) &&
		this->odb->read_text(merge_name_path, target_name, CODE_VCS_MAX_REF) == 0)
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
	if (this->commit->read_ident("", "", ident) != 0) return 1;
	ident_line = code_vcs_ident_text(ident);
	if (this->tree->write_index_tree(tree_oid, files) != 0) return 1;
	parents.push_back(head_sha);
	parents.push_back(merge_sha);
	if (this->commit->build_commit_payload(tree_oid, parents, ident, message, payload) != 0) return 1;
	if (this->odb->write_object("commit", payload, commit_oid) != 0) return 1;
	ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;
	if (this->refs->update_ref_atomic(ref_name, commit_oid, head_sha, ident_line, message) != 0)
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
//VCS_MERGE_CONFLICT_STYLE=diff3 switches the marker layout (P116).
int Ccode_vcs_merge::cmd_merge(std::vector<std::string> &args, Ccode_vcs &vcs)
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
	if (!vcs.find_repo())
	{
		code_vcs_error("not a repository (no .code directory from " + vcs.cwd + ")");
		return 1;
	}
	if (abort_mode) return this->merge_abort();
	if (continue_mode) return this->merge_continue(vcs);
	if (this->refs->read_head(head_ref, head_sha) < 0) return 1;
	if (head_sha.empty())
	{
		code_vcs_error("no commits yet");
		return 1;
	}
	if (this->refs->resolve_commit(target, target_oid) != 0) return 1;
	if (this->commit->collect_ancestors(head_sha, ours_ancestors) != 0) return 1;
	if (this->commit->collect_ancestors(target_oid, theirs_ancestors) != 0) return 1;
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
	if (this->commit->read_commit_files(head_sha, ours_files) != 0) return 1;
	if (this->commit->read_commit_files(target_oid, theirs_files) != 0) return 1;
	fast_forward = head_is_ancestor && !no_ff;
	if (fast_forward)
	{
		result_files = theirs_files;
	}
	else
	{
		if (this->commit->find_merge_base(head_sha, theirs_ancestors, base_oid) != 0) return 1;
		if (base_oid.empty())
		{
			code_vcs_error("refusing to merge unrelated histories");
			return 1;
		}
		if (this->commit->read_commit_files(base_oid, base_files) != 0) return 1;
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
				int style = CODE_VCS_MERGE_STYLE_MERGE;

				code_vcs_strip_trailing_newlines(state_message);
				if (code_vcs_merge_conflict_style(style) != 0) return 1;
				return this->merge_conflict_state(base_files, ours_files, theirs_files,
					result_files, conflicts, target_oid, target, state_message, style);
			}
		}
	}
	if (code_vcs_filter_tree_files(result_files) != 0) return 1;
	if (this->tree->checkout_dirty(result_files, dirty) != 0) return 1;
	if (dirty)
	{
		code_vcs_error("local changes would be overwritten");
		return 1;
	}
	if (this->commit->read_ident("", "", ident) != 0) return 1;
	ident_line = code_vcs_ident_text(ident);
	if (!fast_forward)
	{
		if (this->tree->write_files_tree(result_files, tree_oid, files) != 0) return 1;
		if (!have_message) message = code_vcs_merge_message(target, target_oid);
		code_vcs_strip_trailing_newlines(message);
		parents.push_back(head_sha);
		parents.push_back(target_oid);
		if (this->commit->build_commit_payload(tree_oid, parents, ident, message, payload) != 0) return 1;
		if (this->odb->write_object("commit", payload, commit_oid) != 0) return 1;
	}
	old_files = ours_files;
	if (this->tree->materialize_files(old_files, result_files) != 0) return 1;
	ref_name = head_ref.empty() ? std::string("HEAD") : head_ref;
	if (this->refs->update_ref_atomic(ref_name, fast_forward ? target_oid : commit_oid, head_sha,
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

}

#ifndef CODE_VCS_MERGE_TEST
#define CODE_VCS_MERGE_TEST 0//1
#endif

#if CODE_VCS_MERGE_TEST
#include "all/all_h_include.h"
int main(int argc, char *argv[])
{
	WHERE_I;
	(void)argc;
	(void)argv;
	return 0;
}
#endif
