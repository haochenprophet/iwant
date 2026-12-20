#ifndef _ATOMIC_H
#define _ATOMIC_H

#include "keyword.h"

namespace n__Atomic {
	class C_Atomic :public n_keyword::Ckeyword
	{
	public:
		C_Atomic();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Atomic;

#endif
