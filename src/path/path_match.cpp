#include "path_match.h"
#include "path_parse.h"

#include <ctype.h>

#ifndef PATH_MATCH_TEST
#define PATH_MATCH_TEST 0//1
#endif

namespace n_path {

	static char path_match_fold(char c)
	{
		return (char)tolower((unsigned char)c);
	}

	static bool path_match_wild(const char *pattern, const char *text, bool ci)
	{
		const char *star = nullptr;
		const char *resume = nullptr;

		while (*text != 0)
		{
			if (*pattern == '*')
			{
				while (*pattern == '*') ++pattern;
				star = pattern;
				resume = text;
				if (*pattern == 0) return true;
				continue;
			}
			if (*pattern == '?' ||
				(ci ? path_match_fold(*pattern) == path_match_fold(*text) : *pattern == *text))
			{
				++pattern;
				++text;
				continue;
			}
			if (star != nullptr)
			{
				pattern = star;
				++resume;
				text = resume;
				continue;
			}
			return false;
		}
		while (*pattern == '*') ++pattern;
		return *pattern == 0;
	}

	static void path_match_split(const std::string &path, bool windows, std::vector<std::string> &out)
	{
		std::string s = path;
		size_t begin = 0;

		out.clear();
		if (windows)
		{
			for (size_t i = 0; i < s.size(); ++i)
			{
				if (s[i] == '\\') s[i] = '/';
			}
		}
		if (s.compare(0, 2, "//") == 0 || (s.size() > 1 && s[0] == '/' && s[1] == '/'))
		{
			out.push_back("//");
			begin = 2;
		}
		else if (!s.empty() && s[0] == '/')
		{
			out.push_back("/");
			begin = 1;
		}
		while (begin <= s.size())
		{
			size_t end = s.find('/', begin);
			std::string item = s.substr(begin, end == std::string::npos ? std::string::npos : end - begin);

			if (!item.empty() && item != ".") out.push_back(item);
			if (end == std::string::npos) break;
			begin = end + 1;
		}
	}

	static bool path_match_segments(const std::vector<std::string> &pat, size_t pi,
		const std::vector<std::string> &seg, size_t si, bool ci)
	{
		if (pi == pat.size()) return si == seg.size();
		if (pat[pi] == "**")
		{
			if (path_match_segments(pat, pi + 1, seg, si, ci)) return true;
			if (si < seg.size()) return path_match_segments(pat, pi, seg, si + 1, ci);
			return false;
		}
		if (si == seg.size()) return false;
		if (!path_match_wild(pat[pi].c_str(), seg[si].c_str(), ci)) return false;
		return path_match_segments(pat, pi + 1, seg, si + 1, ci);
	}

} // namespace n_path

CpathMatch::CpathMatch()
{
	this->name = "CpathMatch";
	this->alias = "path_match";
}

int CpathMatch::my_init(void *p)
{
	this->name = "CpathMatch";
	this->alias = "path_match";
	return 0;
}

size_t CpathMatch::my_size()
{
	return sizeof(CpathMatch);
}

bool CpathMatch::match(const std::string &pattern, const std::string &text, bool case_insensitive)
{
	return path_match_wild(pattern.c_str(), text.c_str(), case_insensitive);
}

bool CpathMatch::match_path(const std::string &pattern, const std::string &path,
	bool windows, bool case_insensitive)
{
	std::vector<std::string> pat;
	std::vector<std::string> seg;
	std::string p = pattern;

	if (windows)
	{
		for (size_t i = 0; i < p.size(); ++i)
		{
			if (p[i] == '\\') p[i] = '/';
		}
	}
	path_match_split(p, windows, pat);
	path_match_split(path, windows, seg);
	return path_match_segments(pat, 0, seg, 0, case_insensitive);
}

bool CpathMatch::has_extension(const std::string &path, const std::string &extensions)
{
	std::string ext = CpathParse::ext(path);
	std::string list = extensions;
	size_t begin = 0;
	std::string folded_ext;

	if (!ext.empty() && ext[0] == '.') ext = ext.substr(1);
	for (size_t i = 0; i < ext.size(); ++i) ext[i] = path_match_fold(ext[i]);
	if (ext.empty()) return false;
	while (begin <= list.size())
	{
		size_t end = list.find_first_of(",; ", begin);
		std::string token = list.substr(begin, end == std::string::npos ? std::string::npos : end - begin);

		if (!token.empty() && token[0] == '.') token = token.substr(1);
		for (size_t i = 0; i < token.size(); ++i) token[i] = path_match_fold(token[i]);
		if (!token.empty() && token == ext) return true;
		if (end == std::string::npos) break;
		begin = end + 1;
	}
	return false;
}

std::vector<std::string> CpathMatch::filter(const std::vector<std::string> &paths,
	const std::string &pattern, bool windows, bool case_insensitive)
{
	std::vector<std::string> out;

	for (size_t i = 0; i < paths.size(); ++i)
	{
		if (match_path(pattern, paths[i], windows, case_insensitive)) out.push_back(paths[i]);
	}
	return out;
}

#if PATH_MATCH_TEST
#include <iostream>
int main()
{
	std::cout << CpathMatch::match_path("src/**/*.cpp", "src/a/b/c.cpp", true) << std::endl;
	return 0;
}
#endif
