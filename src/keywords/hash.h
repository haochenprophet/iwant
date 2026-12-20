#ifndef HASH_H
#define HASH_H

#include "keyword.h"

namespace n_hash {
	class Chash :public n_keyword::Ckeyword
	{
	public:
		Chash();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_hash;

#endif
