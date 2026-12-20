#ifndef _BOOL_H
#define _BOOL_H

#include "keyword.h"

namespace n__Bool {
	class C_Bool :public n_keyword::Ckeyword
	{
	public:
		C_Bool();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__Bool;

#endif
