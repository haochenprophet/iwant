#ifndef KEYWORDS_XOR_H
#define KEYWORDS_XOR_H

#include "keyword.h"

namespace n_xor {
	class Cxor :public n_keyword::Ckeyword
	{
	public:
		Cxor();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_xor;

#endif
