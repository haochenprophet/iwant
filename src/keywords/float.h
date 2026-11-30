#ifndef FLOAT_H
#define FLOAT_H

#include "keyword.h"

namespace n_float {
	class Cfloat :public n_keyword::Ckeyword
	{
	public:
		Cfloat();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_float;

#endif
