#ifndef ELSE_H
#define ELSE_H

#include "keyword.h"

namespace n_else {
	class Celse :public n_keyword::Ckeyword
	{
	public:
		Celse();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_else;

#endif
