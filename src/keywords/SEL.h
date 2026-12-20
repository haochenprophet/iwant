#ifndef SEL_H
#define SEL_H

#include "keyword.h"

namespace n_SEL {
	class CSEL :public n_keyword::Ckeyword
	{
	public:
		CSEL();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_SEL;

#endif
