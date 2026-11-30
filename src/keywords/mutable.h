#ifndef MUTABLE_H
#define MUTABLE_H

#include "keyword.h"

namespace n_mutable {
	class Cmutable :public n_keyword::Ckeyword
	{
	public:
		Cmutable();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_mutable;

#endif
