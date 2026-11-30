#ifndef __FUNCTION___H
#define __FUNCTION___H

#include "keyword.h"

namespace n___FUNCTION__ {
	class C__FUNCTION__ :public n_keyword::Ckeyword
	{
	public:
		C__FUNCTION__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___FUNCTION__;

#endif
