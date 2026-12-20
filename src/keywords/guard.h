#ifndef GUARD_H
#define GUARD_H

#include "keyword.h"

namespace n_guard {
	class Cguard :public n_keyword::Ckeyword
	{
	public:
		Cguard();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_guard;

#endif
