#ifndef NAMEOF_H
#define NAMEOF_H

#include "keyword.h"

namespace n_nameof {
	class Cnameof :public n_keyword::Ckeyword
	{
	public:
		Cnameof();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nameof;

#endif
