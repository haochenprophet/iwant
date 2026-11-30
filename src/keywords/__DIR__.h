#ifndef __DIR___H
#define __DIR___H

#include "keyword.h"

namespace n___DIR__ {
	class C__DIR__ :public n_keyword::Ckeyword
	{
	public:
		C__DIR__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___DIR__;

#endif
