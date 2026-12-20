#ifndef UNALIAS_H
#define UNALIAS_H

#include "keyword.h"

namespace n_unalias {
	class Cunalias :public n_keyword::Ckeyword
	{
	public:
		Cunalias();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unalias;

#endif
