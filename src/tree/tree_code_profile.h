#ifndef TREE_CODE_PROFILE_H
#define TREE_CODE_PROFILE_H

#include <map>
#include <set>
#include <string>
#include <vector>

namespace n_tree {

	//Data-driven language profile for the generic code-tree builder. Profiles are
	//loaded from ai/tree-class/knowledge/tree_languages.kdb; the C++ fallback is
	//deliberately language-neutral (token/block skeleton only).
	struct CtreeCodeProfile
	{
		std::string code;
		std::string name;
		std::string family;//brace, indent, end, shell, objc, generic
		std::vector<std::string> aliases;
		std::vector<std::string> extensions;

		bool semicolon_statements;
		bool name_first;
		bool preprocessor;
		bool brace_blocks;

		bool hash_comment;
		bool slash_comment;
		bool star_comment;
		bool dash_comment;
		bool percent_comment;
		bool ruby_begin_comment;

		bool double_string;
		bool single_string;
		bool backtick_string;
		bool triple_string;
		bool lua_long_string;
		bool objc_at_string;

		std::set<std::string> keywords;
		std::vector<std::string> class_words;
		std::vector<std::string> function_words;
		std::vector<std::string> control_words;
		std::vector<std::string> import_words;
		std::vector<std::string> modifier_words;
		std::vector<std::string> type_words;
		std::vector<std::string> literal_words;
		std::set<std::string> class_set;
		std::set<std::string> function_set;
		std::set<std::string> control_set;
		std::set<std::string> import_set;
		std::set<std::string> modifier_set;
		std::set<std::string> type_set;
		std::set<std::string> literal_set;

		std::map<std::string, std::string> block_pairs;//open word/token -> close word/token
		std::set<std::string> branch_words;//else/elsif/catch/... continuation clauses
		std::set<std::string> annotation_prefixes;//e.g. @
		std::set<std::string> prefix_chars;//@ $ # combined with a following identifier

		CtreeCodeProfile();
		void finalize();
		bool is_class_word(const std::string &word) const;
		bool is_function_word(const std::string &word) const;
		bool is_control_word(const std::string &word) const;
		bool is_import_word(const std::string &word) const;
		bool is_modifier_word(const std::string &word) const;
		bool is_type_word(const std::string &word) const;
		bool is_literal_word(const std::string &word) const;
		bool is_keyword(const std::string &word) const;
	};

	//Profile registry with deterministic default-file lookup.
	class CtreeCodeProfiles
	{
	public:
		std::vector<CtreeCodeProfile> list;
		std::string loaded_path;
		std::string error;
		bool loaded;
	public:
		CtreeCodeProfiles();
		int load_file(const std::string &path);
		int load_default(const std::string &hint = "");
		int find(const std::string &language, CtreeCodeProfile &out) const;
		int find_by_extension(const std::string &extension, CtreeCodeProfile &out) const;
		std::vector<std::string> codes() const;
		static std::string default_profile_path(const std::string &hint = "");
		static CtreeCodeProfile generic_profile();
	private:
		int load_keyword_sidecar(const std::string &profile_path, CtreeCodeProfile &profile);
	};

}

using namespace n_tree;

#endif
