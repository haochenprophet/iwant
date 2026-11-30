#ifndef INLINE_H
#define INLINE_H

#include "keyword.h"

namespace n_inline {
	class Cinline :public n_keyword::Ckeyword
	{
	public:
		Cinline();
		int my_init(void *p=nullptr);
	};
}

using namespace n_inline;

#endif
