#ifndef __M128I_H
#define __M128I_H

#include "keyword.h"

namespace n___m128i {
	class C__m128i :public n_keyword::Ckeyword
	{
	public:
		C__m128i();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___m128i;

#endif
