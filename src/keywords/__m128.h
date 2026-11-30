#ifndef __M128_H
#define __M128_H

#include "keyword.h"

namespace n___m128 {
	class C__m128 :public n_keyword::Ckeyword
	{
	public:
		C__m128();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n___m128;

#endif
