#ifndef TREE_CODE_LEXER_H
#define TREE_CODE_LEXER_H

#include "tree_code_profile.h"
#include "tree_spec.h"

#include <string>
#include <vector>

namespace n_tree {

	//Tokenize source code according to a data-driven language profile. Tokens
	//cover the entire source (except whitespace) and carry full line/offset spans.
	//Indent-family profiles additionally emit indent/dedent tokens; all profiles
	//emit newline tokens where a physical newline ends a token. Diagnostics are
	//appended for unterminated strings/comments and inconsistent indentation.
	int ctree_code_tokenize(const std::string &source, const CtreeCodeProfile &profile,
		std::vector<CtreeToken> &tokens, std::vector<CtreeDiagnostic> &diagnostics,
		int max_tokens = 0);

}

using namespace n_tree;

#endif
