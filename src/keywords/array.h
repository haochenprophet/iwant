#ifndef ARRAY_H
#define ARRAY_H

#include "keyword.h"

namespace n_array {
	class Carray :public n_keyword::Ckeyword
	{
	public:
		Carray();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_array;

#endif
