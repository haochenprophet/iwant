#ifndef FUNCTION_H
#define FUNCTION_H

#include "keyword.h"

namespace n_function {
	class Cfunction :public n_keyword::Ckeyword
	{
	public:
		Cfunction();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_function;

#endif
