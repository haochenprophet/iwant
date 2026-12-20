#ifndef K__CLASS_H
#define K__CLASS_H

#include "keyword.h"

namespace n_k__class {
	class CK_class :public n_keyword::Ckeyword
	{
	public:
		CK_class();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__class;

#endif
