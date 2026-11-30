#ifndef EXTERN_H
#define EXTERN_H

#include "keyword.h"

namespace n_extern {
	class Cextern :public n_keyword::Ckeyword
	{
	public:
		Cextern();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_extern;

#endif
