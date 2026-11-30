#ifndef MODULE_H
#define MODULE_H

#include "keyword.h"

namespace n_module {
	class Cmodule :public n_keyword::Ckeyword
	{
	public:
		Cmodule();
		int my_init(void *p=nullptr);
	};
}

using namespace n_module;

#endif
