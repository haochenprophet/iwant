#ifndef _ELIF_H
#define _ELIF_H

#include "keyword.h"

namespace n__elif {
	class C_elif :public n_keyword::Ckeyword
	{
	public:
		C_elif();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__elif;

#endif
