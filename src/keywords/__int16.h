#ifndef __INT16_H
#define __INT16_H

#include "keyword.h"

namespace n___int16 {
	class C__int16 :public n_keyword::Ckeyword
	{
	public:
		C__int16();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___int16;

#endif
