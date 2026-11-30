#ifndef RAISE_H
#define RAISE_H

#include "keyword.h"

namespace n_raise {
	class Craise :public n_keyword::Ckeyword
	{
	public:
		Craise();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_raise;

#endif
