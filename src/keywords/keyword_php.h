#ifndef KEYWORD_PHP_H
#define KEYWORD_PHP_H

#include "code/code_lexer.h"

#include <vector>

namespace n_keyword {

	//php_expand_alt rewrites PHP alternative syntax (if/endif, foreach/endforeach,
	//for/endfor, while/endwhile, switch/endswitch, declare/enddeclare) into braces
	//before the C-like parser runs. The transform is token based, so it can run
	//inside src/keywords without changing src/code.
	int php_expand_alt(std::vector<CodeToken> &tokens);
}

using namespace n_keyword;

#endif
