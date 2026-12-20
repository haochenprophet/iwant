#ifndef _COMPLEX_H
#define _COMPLEX_H

#include "keyword.h"

namespace n__Complex {
	class C_Complex :public n_keyword::Ckeyword
	{
	public:
		C_Complex();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Complex;

#endif
