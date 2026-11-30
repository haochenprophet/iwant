#ifndef EXPLICIT_H
#define EXPLICIT_H

#include "keyword.h"

namespace n_explicit {
	class Cexplicit :public n_keyword::Ckeyword
	{
	public:
		Cexplicit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_explicit;

#endif
