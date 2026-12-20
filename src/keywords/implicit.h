#ifndef IMPLICIT_H
#define IMPLICIT_H

#include "keyword.h"

namespace n_implicit {
	class Cimplicit :public n_keyword::Ckeyword
	{
	public:
		Cimplicit();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_implicit;

#endif
