#ifndef FALLTHROUGH_H
#define FALLTHROUGH_H

#include "keyword.h"

namespace n_fallthrough {
	class Cfallthrough :public n_keyword::Ckeyword
	{
	public:
		Cfallthrough();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_fallthrough;

#endif
