#ifndef PARAMS_H
#define PARAMS_H

#include "keyword.h"

namespace n_params {
	class Cparams :public n_keyword::Ckeyword
	{
	public:
		Cparams();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_params;

#endif
