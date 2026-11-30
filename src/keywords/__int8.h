#ifndef __INT8_H
#define __INT8_H

#include "keyword.h"

namespace n___int8 {
	class C__int8 :public n_keyword::Ckeyword
	{
	public:
		C__int8();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___int8;

#endif
