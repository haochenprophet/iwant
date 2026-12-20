#ifndef BUILTIN_H
#define BUILTIN_H

#include "keyword.h"

namespace n_builtin {
	class Cbuiltin :public n_keyword::Ckeyword
	{
	public:
		Cbuiltin();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_builtin;

#endif
