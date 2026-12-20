#ifndef CO_RETURN_H
#define CO_RETURN_H

#include "keyword.h"

namespace n_co_return {
	class Cco_return :public n_keyword::Ckeyword
	{
	public:
		Cco_return();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_co_return;

#endif
