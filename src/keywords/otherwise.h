#ifndef OTHERWISE_H
#define OTHERWISE_H

#include "keyword.h"

namespace n_otherwise {
	class Cotherwise :public n_keyword::Ckeyword
	{
	public:
		Cotherwise();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_otherwise;

#endif
