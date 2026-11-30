#ifndef ABSTRACT_H
#define ABSTRACT_H

#include "keyword.h"

namespace n_abstract {
	class Cabstract :public n_keyword::Ckeyword
	{
	public:
		Cabstract();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_abstract;

#endif
