#ifndef AND_EQ_H
#define AND_EQ_H

#include "keyword.h"

namespace n_and_eq {
	class Cand_eq :public n_keyword::Ckeyword
	{
	public:
		Cand_eq();
		int my_init(void *p=nullptr);
	};
}

using namespace n_and_eq;

#endif
