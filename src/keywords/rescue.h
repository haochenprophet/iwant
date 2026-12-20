#ifndef RESCUE_H
#define RESCUE_H

#include "keyword.h"

namespace n_rescue {
	class Crescue :public n_keyword::Ckeyword
	{
	public:
		Crescue();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_rescue;

#endif
