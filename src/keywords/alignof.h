#ifndef ALIGNOF_H
#define ALIGNOF_H

#include "keyword.h"

namespace n_alignof {
	class Calignof :public n_keyword::Ckeyword
	{
	public:
		Calignof();
		int my_init(void *p=nullptr);
	};
}

using namespace n_alignof;

#endif
