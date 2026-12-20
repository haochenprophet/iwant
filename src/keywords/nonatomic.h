#ifndef NONATOMIC_H
#define NONATOMIC_H

#include "keyword.h"

namespace n_nonatomic {
	class Cnonatomic :public n_keyword::Ckeyword
	{
	public:
		Cnonatomic();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_nonatomic;

#endif
