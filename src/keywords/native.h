#ifndef NATIVE_H
#define NATIVE_H

#include "keyword.h"

namespace n_native {
	class Cnative :public n_keyword::Ckeyword
	{
	public:
		Cnative();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_native;

#endif
