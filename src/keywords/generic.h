#ifndef GENERIC_H
#define GENERIC_H

#include "keyword.h"

namespace n_generic {
	class Cgeneric :public n_keyword::Ckeyword
	{
	public:
		Cgeneric();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_generic;

#endif
