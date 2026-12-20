#ifndef FIXED_H
#define FIXED_H

#include "keyword.h"

namespace n_fixed {
	class Cfixed :public n_keyword::Ckeyword
	{
	public:
		Cfixed();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_fixed;

#endif
