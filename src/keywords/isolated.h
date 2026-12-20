#ifndef ISOLATED_H
#define ISOLATED_H

#include "keyword.h"

namespace n_isolated {
	class Cisolated :public n_keyword::Ckeyword
	{
	public:
		Cisolated();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_isolated;

#endif
