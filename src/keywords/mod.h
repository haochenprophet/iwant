#ifndef MOD_H
#define MOD_H

#include "keyword.h"

namespace n_mod {
	class Cmod :public n_keyword::Ckeyword
	{
	public:
		Cmod();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_mod;

#endif
