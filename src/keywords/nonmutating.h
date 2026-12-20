#ifndef NONMUTATING_H
#define NONMUTATING_H

#include "keyword.h"

namespace n_nonmutating {
	class Cnonmutating :public n_keyword::Ckeyword
	{
	public:
		Cnonmutating();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nonmutating;

#endif
