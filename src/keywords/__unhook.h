#ifndef __UNHOOK_H
#define __UNHOOK_H

#include "keyword.h"

namespace n___unhook {
	class C__unhook :public n_keyword::Ckeyword
	{
	public:
		C__unhook();
		int my_init(void *p=nullptr);
	};
}

using namespace n___unhook;

#endif
