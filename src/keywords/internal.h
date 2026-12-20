#ifndef INTERNAL_H
#define INTERNAL_H

#include "keyword.h"

namespace n_internal {
	class Cinternal :public n_keyword::Ckeyword
	{
	public:
		Cinternal();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_internal;

#endif
