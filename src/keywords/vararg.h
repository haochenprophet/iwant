#ifndef VARARG_H
#define VARARG_H

#include "keyword.h"

namespace n_vararg {
	class Cvararg :public n_keyword::Ckeyword
	{
	public:
		Cvararg();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_vararg;

#endif
