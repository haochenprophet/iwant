#ifndef WITH_H
#define WITH_H

#include "keyword.h"

namespace n_with {
	class Cwith :public n_keyword::Ckeyword
	{
	public:
		Cwith();
		int my_init(void *p=nullptr);
	};
}

using namespace n_with;

#endif
