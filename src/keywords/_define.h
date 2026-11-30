#ifndef _DEFINE_H
#define _DEFINE_H

#include "keyword.h"

namespace n__define {
	class C_define :public n_keyword::Ckeyword
	{
	public:
		C_define();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__define;

#endif
