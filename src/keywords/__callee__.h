#ifndef __CALLEE___H
#define __CALLEE___H

#include "keyword.h"

namespace n___callee__ {
	class C__callee__ :public n_keyword::Ckeyword
	{
	public:
		C__callee__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___callee__;

#endif
