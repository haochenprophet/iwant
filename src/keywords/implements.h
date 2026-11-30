#ifndef IMPLEMENTS_H
#define IMPLEMENTS_H

#include "keyword.h"

namespace n_implements {
	class Cimplements :public n_keyword::Ckeyword
	{
	public:
		Cimplements();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_implements;

#endif
