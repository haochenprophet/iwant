#ifndef CALLABLE_H
#define CALLABLE_H

#include "keyword.h"

namespace n_callable {
	class Ccallable :public n_keyword::Ckeyword
	{
	public:
		Ccallable();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_callable;

#endif
