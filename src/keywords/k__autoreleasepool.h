#ifndef K__AUTORELEASEPOOL_H
#define K__AUTORELEASEPOOL_H

#include "keyword.h"

namespace n_k__autoreleasepool {
	class CK_autoreleasepool :public n_keyword::Ckeyword
	{
	public:
		CK_autoreleasepool();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__autoreleasepool;

#endif
