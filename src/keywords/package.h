#ifndef PACKAGE_H
#define PACKAGE_H

#include "keyword.h"

namespace n_package {
	class Cpackage :public n_keyword::Ckeyword
	{
	public:
		Cpackage();
		int my_init(void *p=nullptr);
	};
}

using namespace n_package;

#endif
