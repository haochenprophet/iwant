#ifndef _INCLUDE_H
#define _INCLUDE_H

#include "keyword.h"

namespace n__include {
	class C_include :public n_keyword::Ckeyword
	{
	public:
		C_include();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__include;

#endif
