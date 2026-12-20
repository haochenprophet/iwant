#ifndef TYPEALIAS_H
#define TYPEALIAS_H

#include "keyword.h"

namespace n_typealias {
	class Ctypealias :public n_keyword::Ckeyword
	{
	public:
		Ctypealias();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_typealias;

#endif
