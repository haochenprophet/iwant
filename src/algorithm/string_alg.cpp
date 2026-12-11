#include "string_alg.h"
#include <algorithm>
#include <cctype>

namespace
{
	//KMP failure table: next[i] = length of the longest proper prefix of pat[0..i]
	//which is also a suffix of pat[0..i]
	std::vector<std::size_t> kmp_next(const std::string &pat)
	{
		std::vector<std::size_t> next(pat.size(), 0);
		std::size_t k, i;

		for (k = 0, i = 1; i < pat.size(); i++)
		{
			while (k > 0 && pat[i] != pat[k]) k = next[k - 1];
			if (pat[i] == pat[k]) k++;
			next[i] = k;
		}
		return next;
	}
}

int Cstring_alg::my_init(void *p)
{
	this->name = "Cstring_alg";
	this->alias = "string_alg";
	return 0;
}

Cstring_alg::Cstring_alg()
{
	this->my_init();
}

int Cstring_alg::kmp_find(const std::string& text, const std::string& pat)
{
	std::vector<std::size_t> next;
	std::size_t i, j;

	if (pat.empty() || pat.size() > text.size()) return -1;
	next = kmp_next(pat);
	for (j = 0, i = 0; i < text.size(); i++)
	{
		while (j > 0 && text[i] != pat[j]) j = next[j - 1];
		if (text[i] == pat[j]) j++;//j < pat.size() here: a full match returns below
		if (j == pat.size()) return static_cast<int>(i + 1 - pat.size());
	}
	return -1;
}

std::vector<int> Cstring_alg::kmp_all(const std::string& text, const std::string& pat)
{
	std::vector<std::size_t> next;
	std::vector<int> out;
	std::size_t i, j;

	if (pat.empty() || pat.size() > text.size()) return out;
	next = kmp_next(pat);
	for (j = 0, i = 0; i < text.size(); i++)
	{
		while (j > 0 && text[i] != pat[j]) j = next[j - 1];
		if (text[i] == pat[j]) j++;//j < pat.size() here: a full match is consumed below
		if (j == pat.size())
		{
			out.push_back(static_cast<int>(i + 1 - pat.size()));
			j = next[j - 1];//overlaps are allowed: fall back and keep scanning
		}
	}
	return out;
}

int Cstring_alg::rabin_karp(const std::string& text, const std::string& pat)
{
	const unsigned long long base = 257;
	std::size_t i, m = pat.size(), n = text.size();
	unsigned long long pat_hash = 0, win_hash = 0, high = 1;

	if (m == 0 || m > n) return -1;
	for (i = 0; i + 1 < m; i++) high *= base;//high = base^(m-1)
	for (i = 0; i < m; i++)
	{
		pat_hash = pat_hash * base + static_cast<unsigned char>(pat[i]);
		win_hash = win_hash * base + static_cast<unsigned char>(text[i]);
	}
	for (i = 0; ; i++)
	{
		if (pat_hash == win_hash && 0 == text.compare(i, m, pat)) return static_cast<int>(i);
		if (i + m >= n) break;
		win_hash = (win_hash - static_cast<unsigned long long>(static_cast<unsigned char>(text[i])) * high) * base
			+ static_cast<unsigned char>(text[i + m]);
	}
	return -1;
}

int Cstring_alg::levenshtein(const std::string& a, const std::string& b)
{
	std::size_t i, j, n = a.size(), m = b.size();
	std::vector<int> prev(m + 1), cur(m + 1);

	for (j = 0; j <= m; j++) prev[j] = static_cast<int>(j);
	for (i = 1; i <= n; i++)
	{
		cur[0] = static_cast<int>(i);
		for (j = 1; j <= m; j++)
		{
			int cost = (a[i - 1] == b[j - 1]) ? 0 : 1;

			cur[j] = std::min(prev[j - 1] + cost, std::min(prev[j], cur[j - 1]) + 1);
		}
		prev.swap(cur);
	}
	return prev[m];
}

std::string Cstring_alg::longest_common_subsequence(const std::string& a, const std::string& b)
{
	std::size_t i, j, n = a.size(), m = b.size();
	std::vector<std::vector<int>> dp;
	std::string out;

	if (n == 0 || m == 0) return out;
	dp.assign(n + 1, std::vector<int>(m + 1, 0));
	for (i = 1; i <= n; i++)
		for (j = 1; j <= m; j++)
			dp[i][j] = (a[i - 1] == b[j - 1]) ? dp[i - 1][j - 1] + 1 : std::max(dp[i - 1][j], dp[i][j - 1]);
	i = n;
	j = m;
	while (i > 0 && j > 0)
	{
		if (a[i - 1] == b[j - 1])
		{
			out.push_back(a[i - 1]);
			i--;
			j--;
		}
		else if (dp[i - 1][j] >= dp[i][j - 1]) i--;
		else j--;
	}
	std::reverse(out.begin(), out.end());
	return out;
}

int Cstring_alg::longest_common_substring(const std::string& a, const std::string& b)
{
	std::size_t i, j, n = a.size(), m = b.size(), best = 0;
	std::vector<std::size_t> prev(m + 1, 0), cur(m + 1, 0);

	for (i = 1; i <= n; i++)
	{
		for (j = 1; j <= m; j++)
		{
			cur[j] = (a[i - 1] == b[j - 1]) ? prev[j - 1] + 1 : 0;
			if (cur[j] > best) best = cur[j];
		}
		prev.swap(cur);
	}
	return static_cast<int>(best);
}

bool Cstring_alg::is_palindrome(const std::string& s)
{
	std::size_t i = 0, j = s.size();

	while (i < j)
	{
		j--;
		if (s[i] != s[j]) return false;
		i++;
	}
	return true;
}

bool Cstring_alg::is_anagram(const std::string& a, const std::string& b)
{
	int count[256] = {0};
	std::size_t i;

	if (a.size() != b.size()) return false;
	for (i = 0; i < a.size(); i++)
	{
		count[static_cast<unsigned char>(a[i])]++;
		count[static_cast<unsigned char>(b[i])]--;
	}
	for (i = 0; i < 256; i++)
		if (count[i] != 0) return false;
	return true;
}

int Cstring_alg::hamming(const std::string& a, const std::string& b)
{
	int distance = 0;
	std::size_t i;

	if (a.size() != b.size()) return -1;
	for (i = 0; i < a.size(); i++)
		if (a[i] != b[i]) distance++;
	return distance;
}

std::string Cstring_alg::reverse_words(const std::string& s)
{
	std::size_t i = 0, start, k;
	std::vector<std::string> words;
	std::string out;

	while (i < s.size())
	{
		while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) i++;
		start = i;
		while (i < s.size() && !std::isspace(static_cast<unsigned char>(s[i]))) i++;
		if (start < i) words.push_back(s.substr(start, i - start));
	}
	for (k = words.size(); k > 0; k--)
	{
		out += words[k - 1];
		if (k > 1) out += ' ';//normalize separators to one space
	}
	return out;
}

#ifndef STRING_ALG_TEST
#define STRING_ALG_TEST 0//1
#endif

#if STRING_ALG_TEST
#include INCLUDE_ALL_H
int main(int argc, char *argv[])
{
	WHERE_I;

	return 0;
}
#endif
