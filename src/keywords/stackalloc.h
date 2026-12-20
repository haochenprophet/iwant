#ifndef STACKALLOC_H
#define STACKALLOC_H

#include "keyword.h"

namespace n_stackalloc {
	class Cstackalloc :public n_keyword::Ckeyword
	{
	public:
		Cstackalloc();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_stackalloc;

#endif
