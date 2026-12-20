#ifndef ASSOCIATEDTYPE_H
#define ASSOCIATEDTYPE_H

#include "keyword.h"

namespace n_associatedtype {
	class Cassociatedtype :public n_keyword::Ckeyword
	{
	public:
		Cassociatedtype();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_associatedtype;

#endif
