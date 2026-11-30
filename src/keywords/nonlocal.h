#ifndef NONLOCAL_H
#define NONLOCAL_H

#include "keyword.h"

namespace n_nonlocal {
	class Cnonlocal :public n_keyword::Ckeyword
	{
	public:
		Cnonlocal();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nonlocal;

#endif
