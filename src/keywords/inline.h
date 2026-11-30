#ifndef INLINE_H
#define INLINE_H

#include "keyword.h"

namespace n_inline {
	class Cinline :public n_keyword::Ckeyword
	{
	public:
		Cinline();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_inline;

#endif
