#ifndef __MULTIPLE_INHERITANCE_H
#define __MULTIPLE_INHERITANCE_H

#include "keyword.h"

namespace n___multiple_inheritance {
	class C__multiple_inheritance :public n_keyword::Ckeyword
	{
	public:
		C__multiple_inheritance();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___multiple_inheritance;

#endif
