#ifndef __VIRTUAL_INHERITANCE_H
#define __VIRTUAL_INHERITANCE_H

#include "keyword.h"

namespace n___virtual_inheritance {
	class C__virtual_inheritance :public n_keyword::Ckeyword
	{
	public:
		C__virtual_inheritance();
		int my_init(void *p=nullptr);
	};
}

using namespace n___virtual_inheritance;

#endif
