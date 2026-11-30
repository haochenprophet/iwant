#ifndef INITONLY_H
#define INITONLY_H

#include "keyword.h"

namespace n_initonly {
	class Cinitonly :public n_keyword::Ckeyword
	{
	public:
		Cinitonly();
		int my_init(void *p=nullptr);
	};
}

using namespace n_initonly;

#endif
