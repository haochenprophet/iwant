#ifndef K__PACKAGE_H
#define K__PACKAGE_H

#include "keyword.h"

namespace n_k__package {
	class CK_package :public n_keyword::Ckeyword
	{
	public:
		CK_package();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__package;

#endif
