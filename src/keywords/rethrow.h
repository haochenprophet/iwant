#ifndef RETHROW_H
#define RETHROW_H

#include "keyword.h"

namespace n_rethrow {
	class Crethrow :public n_keyword::Ckeyword
	{
	public:
		Crethrow();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_rethrow;

#endif
