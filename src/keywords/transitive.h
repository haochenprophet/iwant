#ifndef TRANSITIVE_H
#define TRANSITIVE_H

#include "keyword.h"

namespace n_transitive {
	class Ctransitive :public n_keyword::Ckeyword
	{
	public:
		Ctransitive();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_transitive;

#endif
