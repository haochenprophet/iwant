#ifndef REF_CLASS_H
#define REF_CLASS_H

#include "keyword.h"

namespace n_ref_class {
	class Cref_class :public n_keyword::Ckeyword
	{
	public:
		Cref_class();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_ref_class;

#endif
