#ifndef _IF_H
#define _IF_H

#include "keyword.h"

namespace n__if {
	class C_if :public n_keyword::Ckeyword
	{
	public:
		C_if();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__if;

#endif
