#ifndef NIL_H
#define NIL_H

#include "keyword.h"

namespace n_nil {
	class Cnil :public n_keyword::Ckeyword
	{
	public:
		Cnil();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nil;

#endif
