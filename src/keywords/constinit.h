#ifndef CONSTINIT_H
#define CONSTINIT_H

#include "keyword.h"

namespace n_constinit {
	class Cconstinit :public n_keyword::Ckeyword
	{
	public:
		Cconstinit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_constinit;

#endif
