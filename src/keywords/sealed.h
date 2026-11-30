#ifndef SEALED_H
#define SEALED_H

#include "keyword.h"

namespace n_sealed {
	class Csealed :public n_keyword::Ckeyword
	{
	public:
		Csealed();
		int my_init(void *p=nullptr);
	};
}

using namespace n_sealed;

#endif
