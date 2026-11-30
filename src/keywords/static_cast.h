#ifndef STATIC_CAST_H
#define STATIC_CAST_H

#include "keyword.h"

namespace n_static_cast {
	class Cstatic_cast :public n_keyword::Ckeyword
	{
	public:
		Cstatic_cast();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_static_cast;

#endif
