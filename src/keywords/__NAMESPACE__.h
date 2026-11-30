#ifndef __NAMESPACE___H
#define __NAMESPACE___H

#include "keyword.h"

namespace n___NAMESPACE__ {
	class C__NAMESPACE__ :public n_keyword::Ckeyword
	{
	public:
		C__NAMESPACE__();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___NAMESPACE__;

#endif
