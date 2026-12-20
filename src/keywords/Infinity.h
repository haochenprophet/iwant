#ifndef INFINITY_H
#define INFINITY_H

#include "keyword.h"

namespace n_Infinity {
	class CInfinity :public n_keyword::Ckeyword
	{
	public:
		CInfinity();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_Infinity;

#endif
