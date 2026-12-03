#ifndef UUID_H
#define UUID_H

#include <stdio.h>
#include <iostream>
#include <string>

/* --- libuuid shim: lets us syntax-check object.h without system uuid-dev --- */
typedef unsigned char uuid_t[16];
void uuid_generate(uuid_t out);
void uuid_unparse(const uuid_t uu, char *out);
int uuid_parse(const char *in, uuid_t uu);

#define GUID_LEN 64
#define UUID_FORMAT "%08X%04X%04X%02X%02X%02X%02X%02X%02X%02X%02X"
#define UUID_FORMAT_2 "%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X"

typedef union{
	struct{
		unsigned int   Data1;
		unsigned short Data2;
		unsigned short Data3;
		unsigned char  Data4[8];
	}guid;
	unsigned char uuid[16];
}UUID_U;

namespace n_uuid {
	class Ouuid
	{
	public:
		std::string uuid;
	public:
		Ouuid();
		~Ouuid();
		int create_uuid(std::string & uuid_s, char * format = (char *)UUID_FORMAT);
		int create(char * format=(char *)UUID_FORMAT);
		bool operator==(Ouuid& uuid) { return (this->uuid == uuid.uuid); }
		bool operator==(Ouuid *uuid) { return (this->uuid == uuid->uuid); }
		bool operator==(std::string uuid) { return (this->uuid == uuid); }
	};
}
using namespace n_uuid;

#endif
