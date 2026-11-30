#ifndef __EXCEPT_H
#define __EXCEPT_H

#include "keyword.h"

namespace n___except {
	class C__except :public n_keyword::Ckeyword
	{
	public:
		C__except();
		int my_init(void *p=nullptr);
	};
}

using namespace n___except;

#endif
