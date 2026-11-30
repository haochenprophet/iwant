#ifndef YIELD_H
#define YIELD_H

#include "keyword.h"

namespace n_yield {
	class Cyield :public n_keyword::Ckeyword
	{
	public:
		Cyield();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_yield;

#endif
