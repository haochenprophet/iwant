#ifndef __INT8_H
#define __INT8_H

#include "keyword.h"

namespace n___int8 {
	class C__int8 :public n_keyword::Ckeyword
	{
	public:
		C__int8();
		int my_init(void *p=nullptr);
	};
}

using namespace n___int8;

#endif
