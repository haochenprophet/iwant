#ifndef CORE_H
#define CORE_H

#include "keyword.h"

namespace n_CORE {
	class CCORE :public n_keyword::Ckeyword
	{
	public:
		CCORE();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_CORE;

#endif
