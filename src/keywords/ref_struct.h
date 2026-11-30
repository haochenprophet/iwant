#ifndef REF_STRUCT_H
#define REF_STRUCT_H

#include "keyword.h"

namespace n_ref_struct {
	class Cref_struct :public n_keyword::Ckeyword
	{
	public:
		Cref_struct();
		int my_init(void *p=nullptr);
	};
}

using namespace n_ref_struct;

#endif
