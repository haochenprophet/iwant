#ifndef UINT_H
#define UINT_H

#include "keyword.h"

namespace n_uint {
	class Cuint :public n_keyword::Ckeyword
	{
	public:
		Cuint();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_uint;

#endif
