#ifndef OUT_H
#define OUT_H

#include "keyword.h"

namespace n_out {
	class Cout :public n_keyword::Ckeyword
	{
	public:
		Cout();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_out;

#endif
