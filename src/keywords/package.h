#ifndef PACKAGE_H
#define PACKAGE_H

#include "keyword.h"

namespace n_package {
	class Cpackage :public n_keyword::Ckeyword
	{
	public:
		Cpackage();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_package;

#endif
