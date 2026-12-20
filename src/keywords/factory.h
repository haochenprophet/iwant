#ifndef FACTORY_H
#define FACTORY_H

#include "keyword.h"

namespace n_factory {
	class Cfactory :public n_keyword::Ckeyword
	{
	public:
		Cfactory();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_factory;

#endif
