#ifndef DOUBLE_H
#define DOUBLE_H

#include "keyword.h"

namespace n_double {
	class Cdouble :public n_keyword::Ckeyword
	{
	public:
		Cdouble();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_double;

#endif
