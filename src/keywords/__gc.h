#ifndef __GC_H
#define __GC_H

#include "keyword.h"

namespace n___gc {
	class C__gc :public n_keyword::Ckeyword
	{
	public:
		C__gc();
		int my_init(void *p=nullptr);
	};
}

using namespace n___gc;

#endif
