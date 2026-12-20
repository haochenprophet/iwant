#ifndef __ATTRIBUTE___H
#define __ATTRIBUTE___H

#include "keyword.h"

namespace n___attribute__ {
	class C__attribute__ :public n_keyword::Ckeyword
	{
	public:
		C__attribute__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___attribute__;

#endif
