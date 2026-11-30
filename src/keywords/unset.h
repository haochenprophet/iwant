#ifndef UNSET_H
#define UNSET_H

#include "keyword.h"

namespace n_unset {
	class Cunset :public n_keyword::Ckeyword
	{
	public:
		Cunset();
		int my_init(void *p=nullptr);
	};
}

using namespace n_unset;

#endif
