#ifndef NOINLINE_H
#define NOINLINE_H

#include "keyword.h"

namespace n_noinline {
	class Cnoinline :public n_keyword::Ckeyword
	{
	public:
		Cnoinline();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_noinline;

#endif
