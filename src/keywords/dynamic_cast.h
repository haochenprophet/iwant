#ifndef DYNAMIC_CAST_H
#define DYNAMIC_CAST_H

#include "keyword.h"

namespace n_dynamic_cast {
	class Cdynamic_cast :public n_keyword::Ckeyword
	{
	public:
		Cdynamic_cast();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_dynamic_cast;

#endif
