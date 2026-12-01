#ifndef OBJECT_ROWS_TEXT_H
#define OBJECT_ROWS_TEXT_H

#include "relation/relation_row.h"
#include "object/object_family.h"
#include <string>
#include <list>

/*
 Round 044: graph rows <-> line text (no database).
 Format (one row per line, LF separated):
   R|<source_uuid>|<type>|<target_uuid>
   F|<uuid>|<nextsibling_uuid>
 Fields must not contain '|' or newline; the parser rejects such rows.
*/

namespace n_object_text {

	inline bool valid_field(const std::string &s)
	{
		if (s.find('|') != std::string::npos) return false;
		if (s.find('\n') != std::string::npos) return false;
		if (s.find('\r') != std::string::npos) return false;
		return true;
	}

	inline std::string rows_to_text(const std::list<n_relation::RelationRow> &rels,
		const std::list<n_object_family::FamilyRow> &fams)
	{
		std::string out;
		std::list<n_relation::RelationRow>::const_iterator r;
		for (r = rels.begin(); r != rels.end(); ++r)
		{
			if (!valid_field(r->uuid) || !valid_field(r->type) || !valid_field(r->value_uuid)) continue;
			out += "R|" + r->uuid + "|" + r->type + "|" + r->value_uuid + "\n";
		}
		std::list<n_object_family::FamilyRow>::const_iterator f;
		for (f = fams.begin(); f != fams.end(); ++f)
		{
			if (!valid_field(f->uuid) || !valid_field(f->nextsibling)) continue;
			out += "F|" + f->uuid + "|" + f->nextsibling + "\n";
		}
		return out;
	}

	inline int split_pipes(const std::string &line, std::string *out, int max)
	{
		int n = 0;
		size_t start = 0;
		while (n < max)
		{
			size_t p = line.find('|', start);
			if (p == std::string::npos)
			{
				out[n++] = line.substr(start);
				return n;
			}
			out[n++] = line.substr(start, p - start);
			start = p + 1;
		}
		return -1;//too many fields
	}

	inline bool rows_from_text(const std::string &text,
		std::list<n_relation::RelationRow> &rels,
		std::list<n_object_family::FamilyRow> &fams)
	{
		size_t pos = 0;
		while (pos <= text.size())
		{
			size_t e = text.find('\n', pos);
			std::string line = (e == std::string::npos) ? text.substr(pos) : text.substr(pos, e - pos);
			if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
			pos = (e == std::string::npos) ? text.size() + 1 : e + 1;
			if (line.empty()) continue;
			if (line.size() < 2 || line[1] != '|') return false;

			std::string parts[4];
			int n = split_pipes(line, parts, 4);
			if (line[0] == 'R')
			{
				if (n != 4) return false;
				rels.push_back(n_relation::RelationRow(parts[1].c_str(), parts[2].c_str(), parts[3].c_str()));
			}
			else if (line[0] == 'F')
			{
				if (n != 3) return false;
				fams.push_back(n_object_family::FamilyRow(parts[1].c_str(), parts[2].c_str()));
			}
			else return false;
		}
		return true;
	}

}//namespace n_object_text

#endif
