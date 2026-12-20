#ifndef CO_YIELD_H
#define CO_YIELD_H

#include "keyword.h"

namespace n_co_yield {
	class Cco_yield :public n_keyword::Ckeyword
	{
	public:
		Cco_yield();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_co_yield;

#endif
