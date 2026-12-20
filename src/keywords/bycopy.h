#ifndef BYCOPY_H
#define BYCOPY_H

#include "keyword.h"

namespace n_bycopy {
	class Cbycopy :public n_keyword::Ckeyword
	{
	public:
		Cbycopy();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_bycopy;

#endif
