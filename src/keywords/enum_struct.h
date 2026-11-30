#ifndef ENUM_STRUCT_H
#define ENUM_STRUCT_H

#include "keyword.h"

namespace n_enum_struct {
	class Cenum_struct :public n_keyword::Ckeyword
	{
	public:
		Cenum_struct();
		int my_init(void *p=nullptr);
		int execute(n_keyword::Ccontext *ctx);
	};
}

using namespace n_enum_struct;

#endif
