#ifndef SOME_H
#define SOME_H

#include "keyword.h"

namespace n_some {
	class Csome :public n_keyword::Ckeyword
	{
	public:
		Csome();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_some;

#endif
