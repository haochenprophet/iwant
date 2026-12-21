#ifndef TREE_CODE_H
#define TREE_CODE_H

#include "tree.h"
#include "tree_code_profile.h"
#include "tree_code_lexer.h"

#include <string>
#include <vector>

namespace n_tree {

	//Language-neutral code tree builder. Profiles are data-driven
	//(ai/tree-class/knowledge/tree_languages.kdb); unknown languages get a
	//documented generic token/block tree with an "unknown-language" diagnostic
	//instead of being mislabeled as C++.
	//
	//Code tree nodes carry kind/name/value/type/role, full source spans
	//(line/col/end_line/end_col/offset/length), token_begin/token_end ranges
	//into Ctree::tokens, and attrs for modifiers/bases/returns/operators.
	//Statements and expressions are explicit so a future interpreter can walk
	//the tree; Ctree::source_text and Ctree::tokens provide raw material.
	class Ctree_code_builder : public Object
	{
	public:
		CtreeCodeProfiles profiles;
		std::string profile_path;
		std::string last_error;
	public:
		Ctree_code_builder();
		~Ctree_code_builder();
		int my_init(void *p = nullptr);
		size_t my_size() { return sizeof(Ctree_code_builder); }

		int load_profiles(const std::string &path = "");
		std::vector<std::string> languages() const;
		bool supports(const std::string &language) const;
		//Resolves explicit language/alias > extension > shebang/content hint > generic.
		std::string detect_language(const std::string &path, const std::string &content = "",
			const std::string &explicit_language = "") const;

		//0 success; tokens/diagnostics filled. Never fails for valid source text.
		int tokenize_text(const std::string &source, const std::string &language,
			std::vector<CtreeToken> &tokens, std::vector<CtreeDiagnostic> &diagnostics);
		int tokenize_file(const std::string &path, const std::string &language,
			std::vector<CtreeToken> &tokens, std::vector<CtreeDiagnostic> &diagnostics,
			std::string *error = nullptr);

		//0 success, <0 I/O failure. The resulting node count/root is on out.
		int build(Ctree &out, const std::string &path, const std::string &language = "",
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_text(Ctree &out, const std::string &source, const std::string &language = "",
			const CtreeBuildOptions &opt = CtreeBuildOptions());
		int build_tokens(Ctree &out, const std::vector<CtreeToken> &tokens, const std::string &language,
			const CtreeBuildOptions &opt = CtreeBuildOptions());

		//Interop: convert legacy Ccode_tree code_tree/1 JSON into a Ctree.
		int build_from_code_tree_json(Ctree &out, const std::string &legacy_json,
			const CtreeBuildOptions &opt = CtreeBuildOptions());
	};

}

using namespace n_tree;

#endif
