#ifndef INOUT_H
#define INOUT_H

#include "keyword.h"

namespace n_inout {
	class Cinout :public n_keyword::Ckeyword
	{
	public:
		Cinout();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_inout;

#endif
