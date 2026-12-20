#ifndef SPMD_H
#define SPMD_H

#include "keyword.h"

namespace n_spmd {
	class Cspmd :public n_keyword::Ckeyword
	{
	public:
		Cspmd();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_spmd;

#endif
