#ifndef ATOMIC_H
#define ATOMIC_H

#include "keyword.h"

namespace n_atomic {
	class Catomic :public n_keyword::Ckeyword
	{
	public:
		Catomic();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_atomic;

#endif
