#ifndef UNOWNED_H
#define UNOWNED_H

#include "keyword.h"

namespace n_unowned {
	class Cunowned :public n_keyword::Ckeyword
	{
	public:
		Cunowned();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unowned;

#endif
