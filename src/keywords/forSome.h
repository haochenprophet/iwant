#ifndef FORSOME_H
#define FORSOME_H

#include "keyword.h"

namespace n_forSome {
	class CforSome :public n_keyword::Ckeyword
	{
	public:
		CforSome();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_forSome;

#endif
