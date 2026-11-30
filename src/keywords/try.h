#ifndef TRY_H
#define TRY_H

#include "keyword.h"

namespace n_try {
	class Ctry :public n_keyword::Ckeyword
	{
	public:
		Ctry();
		int my_init(void *p=nullptr);
	};
}

using namespace n_try;

#endif
