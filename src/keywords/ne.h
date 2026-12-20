#ifndef NE_H
#define NE_H

#include "keyword.h"

namespace n_ne {
	class Cne :public n_keyword::Ckeyword
	{
	public:
		Cne();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_ne;

#endif
