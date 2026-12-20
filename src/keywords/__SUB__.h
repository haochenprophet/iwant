#ifndef __SUB___H
#define __SUB___H

#include "keyword.h"

namespace n___SUB__ {
	class C__SUB__ :public n_keyword::Ckeyword
	{
	public:
		C__SUB__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___SUB__;

#endif
