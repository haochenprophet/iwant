#ifndef __INT32_H
#define __INT32_H

#include "keyword.h"

namespace n___int32 {
	class C__int32 :public n_keyword::Ckeyword
	{
	public:
		C__int32();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___int32;

#endif
