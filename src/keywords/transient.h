#ifndef TRANSIENT_H
#define TRANSIENT_H

#include "keyword.h"

namespace n_transient {
	class Ctransient :public n_keyword::Ckeyword
	{
	public:
		Ctransient();
		int my_init(void *p=nullptr);
	};
}

using namespace n_transient;

#endif
