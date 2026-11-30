#ifndef __M64_H
#define __M64_H

#include "keyword.h"

namespace n___m64 {
	class C__m64 :public n_keyword::Ckeyword
	{
	public:
		C__m64();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___m64;

#endif
