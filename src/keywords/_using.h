#ifndef _USING_H
#define _USING_H

#include "keyword.h"

namespace n__using {
	class C_using :public n_keyword::Ckeyword
	{
	public:
		C_using();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__using;

#endif
