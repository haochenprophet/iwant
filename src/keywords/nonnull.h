#ifndef NONNULL_H
#define NONNULL_H

#include "keyword.h"

namespace n_nonnull {
	class Cnonnull :public n_keyword::Ckeyword
	{
	public:
		Cnonnull();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nonnull;

#endif
