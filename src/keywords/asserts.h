#ifndef ASSERTS_H
#define ASSERTS_H

#include "keyword.h"

namespace n_asserts {
	class Casserts :public n_keyword::Ckeyword
	{
	public:
		Casserts();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_asserts;

#endif
