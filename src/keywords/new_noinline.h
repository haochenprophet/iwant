#ifndef NEW_NOINLINE_H
#define NEW_NOINLINE_H

#include "keyword.h"

namespace n_new_noinline {
	class Cnew_noinline :public n_keyword::Ckeyword
	{
	public:
		Cnew_noinline();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_new_noinline;

#endif
