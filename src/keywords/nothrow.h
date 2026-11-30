#ifndef NOTHROW_H
#define NOTHROW_H

#include "keyword.h"

namespace n_nothrow {
	class Cnothrow :public n_keyword::Ckeyword
	{
	public:
		Cnothrow();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nothrow;

#endif
