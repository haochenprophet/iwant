#ifndef ENDIF_H
#define ENDIF_H

#include "keyword.h"

namespace n_endif {
	class Cendif :public n_keyword::Ckeyword
	{
	public:
		Cendif();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_endif;

#endif
