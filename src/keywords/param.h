#ifndef PARAM_H
#define PARAM_H

#include "keyword.h"

namespace n_param {
	class Cparam :public n_keyword::Ckeyword
	{
	public:
		Cparam();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_param;

#endif
