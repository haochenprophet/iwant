#ifndef __TRY_CAST_H
#define __TRY_CAST_H

#include "keyword.h"

namespace n___try_cast {
	class C__try_cast :public n_keyword::Ckeyword
	{
	public:
		C__try_cast();
		int my_init(void *p=nullptr);
	};
}

using namespace n___try_cast;

#endif
