#ifndef UNIQUE_H
#define UNIQUE_H

#include "keyword.h"

namespace n_unique {
	class Cunique :public n_keyword::Ckeyword
	{
	public:
		Cunique();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_unique;

#endif
