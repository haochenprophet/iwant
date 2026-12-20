#ifndef CONSUMING_H
#define CONSUMING_H

#include "keyword.h"

namespace n_consuming {
	class Cconsuming :public n_keyword::Ckeyword
	{
	public:
		Cconsuming();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_consuming;

#endif
