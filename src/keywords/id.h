#ifndef ID_H
#define ID_H

#include "keyword.h"

namespace n_id {
	class Cid :public n_keyword::Ckeyword
	{
	public:
		Cid();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_id;

#endif
