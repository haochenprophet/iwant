#ifndef PART_H
#define PART_H

#include "keyword.h"

namespace n_part {
	class Cpart :public n_keyword::Ckeyword
	{
	public:
		Cpart();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_part;

#endif
