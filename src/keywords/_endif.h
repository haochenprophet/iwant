#ifndef _ENDIF_H
#define _ENDIF_H

#include "keyword.h"

namespace n__endif {
	class C_endif :public n_keyword::Ckeyword
	{
	public:
		C_endif();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n__endif;

#endif
