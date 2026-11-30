#ifndef VAR_H
#define VAR_H

#include "keyword.h"

namespace n_var {
	class Cvar :public n_keyword::Ckeyword
	{
	public:
		Cvar();
		int my_init(void *p=nullptr);
	};
}

using namespace n_var;

#endif
