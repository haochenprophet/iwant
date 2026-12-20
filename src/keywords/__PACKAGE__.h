#ifndef __PACKAGE___H
#define __PACKAGE___H

#include "keyword.h"

namespace n___PACKAGE__ {
	class C__PACKAGE__ :public n_keyword::Ckeyword
	{
	public:
		C__PACKAGE__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___PACKAGE__;

#endif
