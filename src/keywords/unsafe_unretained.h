#ifndef UNSAFE_UNRETAINED_H
#define UNSAFE_UNRETAINED_H

#include "keyword.h"

namespace n_unsafe_unretained {
	class Cunsafe_unretained :public n_keyword::Ckeyword
	{
	public:
		Cunsafe_unretained();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unsafe_unretained;

#endif
