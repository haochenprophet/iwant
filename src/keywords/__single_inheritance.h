#ifndef __SINGLE_INHERITANCE_H
#define __SINGLE_INHERITANCE_H

#include "keyword.h"

namespace n___single_inheritance {
	class C__single_inheritance :public n_keyword::Ckeyword
	{
	public:
		C__single_inheritance();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___single_inheritance;

#endif
