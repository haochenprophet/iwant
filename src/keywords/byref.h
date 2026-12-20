#ifndef BYREF_H
#define BYREF_H

#include "keyword.h"

namespace n_byref {
	class Cbyref :public n_keyword::Ckeyword
	{
	public:
		Cbyref();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_byref;

#endif
