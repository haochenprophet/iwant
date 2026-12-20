#ifndef NULLABLE_H
#define NULLABLE_H

#include "keyword.h"

namespace n_nullable {
	class Cnullable :public n_keyword::Ckeyword
	{
	public:
		Cnullable();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nullable;

#endif
