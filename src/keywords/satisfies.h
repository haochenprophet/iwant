#ifndef SATISFIES_H
#define SATISFIES_H

#include "keyword.h"

namespace n_satisfies {
	class Csatisfies :public n_keyword::Ckeyword
	{
	public:
		Csatisfies();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_satisfies;

#endif
