#ifndef OPTIONAL_H
#define OPTIONAL_H

#include "keyword.h"

namespace n_optional {
	class Coptional :public n_keyword::Ckeyword
	{
	public:
		Coptional();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_optional;

#endif
