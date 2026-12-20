#ifndef TO_H
#define TO_H

#include "keyword.h"

namespace n_to {
	class Cto :public n_keyword::Ckeyword
	{
	public:
		Cto();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_to;

#endif
