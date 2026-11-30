#ifndef SIGNED_H
#define SIGNED_H

#include "keyword.h"

namespace n_signed {
	class Csigned :public n_keyword::Ckeyword
	{
	public:
		Csigned();
		int my_init(void *p=nullptr);
	};
}

using namespace n_signed;

#endif
