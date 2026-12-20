#ifndef LAZY_H
#define LAZY_H

#include "keyword.h"

namespace n_lazy {
	class Clazy :public n_keyword::Ckeyword
	{
	public:
		Clazy();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_lazy;

#endif
