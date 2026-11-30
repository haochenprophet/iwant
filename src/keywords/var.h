#ifndef VAR_H
#define VAR_H

#include "keyword.h"

namespace n_var {
	class Cvar :public n_keyword::Ckeyword
	{
	public:
		Cvar();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_var;

#endif
