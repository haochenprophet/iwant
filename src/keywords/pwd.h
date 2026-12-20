#ifndef PWD_H
#define PWD_H

#include "keyword.h"

namespace n_pwd {
	class Cpwd :public n_keyword::Ckeyword
	{
	public:
		Cpwd();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_pwd;

#endif
