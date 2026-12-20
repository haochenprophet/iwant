#ifndef INF_H
#define INF_H

#include "keyword.h"

namespace n_Inf {
	class CInf :public n_keyword::Ckeyword
	{
	public:
		CInf();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_Inf;

#endif
