#ifndef KEYWORDS_AND_H
#define KEYWORDS_AND_H

#include "keyword.h"

namespace n_and {
	class Cand :public n_keyword::Ckeyword
	{
	public:
		Cand();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_and;

#endif
