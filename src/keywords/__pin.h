#ifndef __PIN_H
#define __PIN_H

#include "keyword.h"

namespace n___pin {
	class C__pin :public n_keyword::Ckeyword
	{
	public:
		C__pin();
		int my_init(void *p=nullptr);
	};
}

using namespace n___pin;

#endif
