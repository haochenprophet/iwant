#ifndef MUTATING_H
#define MUTATING_H

#include "keyword.h"

namespace n_mutating {
	class Cmutating :public n_keyword::Ckeyword
	{
	public:
		Cmutating();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_mutating;

#endif
