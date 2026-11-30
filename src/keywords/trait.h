#ifndef TRAIT_H
#define TRAIT_H

#include "keyword.h"

namespace n_trait {
	class Ctrait :public n_keyword::Ckeyword
	{
	public:
		Ctrait();
		int my_init(void *p=nullptr);
	};
}

using namespace n_trait;

#endif
