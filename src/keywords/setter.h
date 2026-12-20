#ifndef SETTER_H
#define SETTER_H

#include "keyword.h"

namespace n_setter {
	class Csetter :public n_keyword::Ckeyword
	{
	public:
		Csetter();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_setter;

#endif
