#ifndef K__IMPLEMENTATION_H
#define K__IMPLEMENTATION_H

#include "keyword.h"

namespace n_k__implementation {
	class CK_implementation :public n_keyword::Ckeyword
	{
	public:
		CK_implementation();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__implementation;

#endif
