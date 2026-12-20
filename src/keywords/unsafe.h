#ifndef UNSAFE_H
#define UNSAFE_H

#include "keyword.h"

namespace n_unsafe {
	class Cunsafe :public n_keyword::Ckeyword
	{
	public:
		Cunsafe();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unsafe;

#endif
