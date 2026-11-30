#ifndef __SUPER_H
#define __SUPER_H

#include "keyword.h"

namespace n___super {
	class C__super :public n_keyword::Ckeyword
	{
	public:
		C__super();
		int my_init(void *p=nullptr);
	};
}

using namespace n___super;

#endif
