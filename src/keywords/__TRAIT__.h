#ifndef __TRAIT___H
#define __TRAIT___H

#include "keyword.h"

namespace n___TRAIT__ {
	class C__TRAIT__ :public n_keyword::Ckeyword
	{
	public:
		C__TRAIT__();
		int my_init(void *p=nullptr);
	};
}

using namespace n___TRAIT__;

#endif
