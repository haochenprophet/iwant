#ifndef K__PROPERTY_H
#define K__PROPERTY_H

#include "keyword.h"

namespace n_k__property {
	class CK_property :public n_keyword::Ckeyword
	{
	public:
		CK_property();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_k__property;

#endif
