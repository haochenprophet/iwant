#ifndef STRING_ALG_H
#define STRING_ALG_H

#include "object/object.h"
#include <string>
#include <vector>

namespace n_string_alg {
	class Cstring_alg :public Object
	{
	public:
		Cstring_alg();
		int my_init(void *p=nullptr);
	public:
		static int kmp_find(const std::string& text, const std::string& pat);//first match index, -1 if no match or empty pat
		static std::vector<int> kmp_all(const std::string& text, const std::string& pat);//all match index (overlapping), empty if none
		static int rabin_karp(const std::string& text, const std::string& pat);//first match index, -1 if no match or empty pat
		static int levenshtein(const std::string& a, const std::string& b);//edit distance, 0 if both empty
		static std::string longest_common_subsequence(const std::string& a, const std::string& b);//one LCS, "" if none
		static int longest_common_substring(const std::string& a, const std::string& b);//length, 0 if none
		static bool is_palindrome(const std::string& s);//strict char compare, "" is palindrome
		static bool is_anagram(const std::string& a, const std::string& b);//false if length differ
		static int hamming(const std::string& a, const std::string& b);//-1 if length differ
		static std::string reverse_words(const std::string& s);//reverse word order, single spaces, "" for empty
	};
}

using namespace n_string_alg;

#endif
