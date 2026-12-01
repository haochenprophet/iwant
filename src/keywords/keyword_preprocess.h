#ifndef KEYWORD_PREPROCESS_H
#define KEYWORD_PREPROCESS_H

#include "code/code_lexer.h"

#include <vector>

namespace n_keyword {

	//preprocess_conditions handles the C/C++/Java conditional directives that the
	//runtime supports (#define/#undef/#if/#ifdef/#ifndef/#elif/#else/#endif/#include).
	//It runs on lexer tokens before the parser, so directives never reach the AST.
	int preprocess_conditions(std::vector<CodeToken> &tokens);
}

using namespace n_keyword;

#endif
