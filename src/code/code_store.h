#ifndef CODE_STORE_H
#define CODE_STORE_H

#include "code_knowledge.h"
#include <string>

namespace n_code_store {

	//CcodeStore: knowledge source abstraction.
	//now: kdb text source (validate/export round-trip)
	//next: MySQL `code` database source (Cmy_sql) with same interface.
	class CcodeStore : public Object
	{
	public:
		CcodeKnowledge knowledge;
		std::string source_path;
	public:
		CcodeStore();
		~CcodeStore();
		int my_init(void *p = nullptr);
		int load(char *kdb);
		int validate();
		int export_kdb(char *out_path);
		int export_json(char *out_path);
		int import_json(char *in_path);
		int summary();
		int db_status();
		size_t my_size() { return sizeof(CcodeStore); }
	};
}

using namespace n_code_store;

#endif
