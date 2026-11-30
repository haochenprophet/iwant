#ifndef KEYWORD_SQL_H
#define KEYWORD_SQL_H

#include "object/object.h"
#include "keyword_value.h"

#include <string>

namespace n_keyword {

	//Ckeyword_sql: the SQL profile of the keywords interpreter package.
	//It parses a small relational subset (CREATE/INSERT/SELECT/UPDATE/DELETE)
	//and stores tables in memory. The C++ parser lives in keyword_sql.cpp.
	class Ckeyword_sql : public Object
	{
	public:
		Ckeyword_sql();
		~Ckeyword_sql();
		int my_init(void *p = nullptr);
		int run(const std::string &sql, std::string &out);
		int run_file(const char *path, std::string &out);
		size_t my_size() { return sizeof(Ckeyword_sql); }
	};
}

using namespace n_keyword;

#endif
