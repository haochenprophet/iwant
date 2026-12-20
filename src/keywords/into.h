#ifndef KEYWORDS_INTO_H
#define KEYWORDS_INTO_H

#include "keyword.h"

namespace n_into {
	class Cinto :public n_keyword::Ckeyword
	{
	public:
		Cinto();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_into;

#endif
