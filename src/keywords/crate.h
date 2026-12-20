#ifndef CRATE_H
#define CRATE_H

#include "keyword.h"

namespace n_crate {
	class Ccrate :public n_keyword::Ckeyword
	{
	public:
		Ccrate();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_crate;

#endif
