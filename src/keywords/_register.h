#ifndef _REGISTER_H
#define _REGISTER_H

#include "keyword.h"

namespace n__register {
	class C_register :public n_keyword::Ckeyword
	{
	public:
		C_register();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__register;

#endif
